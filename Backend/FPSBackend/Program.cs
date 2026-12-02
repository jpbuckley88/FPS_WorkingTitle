using System.Security.Cryptography;
using System.Text;
using System.Text.Json.Serialization;
using System.Threading.RateLimiting;
using FPSBackend;
using Microsoft.AspNetCore.RateLimiting;
using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.Options;

// The back end: accounts, wallets (marks) and clans.
//
// A game client is an account: it makes one on first run and keeps the secret in the player's
// profile, logs in with it for a session token, and uses that for everything it asks. To play
// it gets a ticket and hands it to the match server, which redeems it here (with the server
// key) to learn, from a source it can trust, who the player is, what they have and what clan
// they are in. Match servers report what players earn and spend.

var builder = WebApplication.CreateBuilder(args);
builder.Services.Configure<BackendOptions>(builder.Configuration.GetSection("Backend"));
builder.Services.AddDbContext<BackendDb>(db =>
    db.UseSqlite(builder.Configuration.GetConnectionString("Backend") ?? "Data Source=fpsbackend.db"));
builder.Services.ConfigureHttpJsonOptions(json =>
    json.SerializerOptions.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull);
builder.Services.AddRateLimiter(limiter =>
{
    limiter.RejectionStatusCode = StatusCodes.Status429TooManyRequests;
    limiter.AddPolicy("accounts", http => RateLimitPartition.GetFixedWindowLimiter(
        http.Connection.RemoteIpAddress?.ToString() ?? "local",
        _ => new FixedWindowRateLimiterOptions
        {
            PermitLimit = Math.Max(1, http.RequestServices.GetRequiredService<IOptions<BackendOptions>>().Value.AccountsPerMinute),
            Window = TimeSpan.FromMinutes(1),
        }));
});

var app = builder.Build();
using (var scope = app.Services.CreateScope())
{
    scope.ServiceProvider.GetRequiredService<BackendDb>().Database.EnsureCreated();
}
app.UseRateLimiter();

if (string.IsNullOrEmpty(app.Services.GetRequiredService<IOptions<BackendOptions>>().Value.ServerKey))
{
    app.Logger.LogWarning("Backend:ServerKey is not set, so no match server can redeem tickets or change balances.");
}

app.MapGet("/", () => Results.Ok(new { service = "fps-backend", version = 1 }));

// ---- Accounts and sessions ----

app.MapPost("/v1/accounts", async (CreateAccountRequest request, BackendDb db, IOptions<BackendOptions> options) =>
{
    var secret = Api.NewSecret();
    var account = new Account
    {
        Name = Api.CleanPlayerName(request.Name),
        SecretHash = Api.Hash(secret),
        Marks = options.Value.StartingBalance,
        CreatedAt = DateTime.UtcNow,
    };
    db.Accounts.Add(account);
    await db.SaveChangesAsync();
    return Results.Ok(new CreateAccountResponse(account.Id, secret));
}).RequireRateLimiting("accounts");

app.MapPost("/v1/sessions", async (CreateSessionRequest request, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await db.Accounts.FindAsync(request.AccountId);
    if (account is null || !Api.SameHash(account.SecretHash, Api.Hash(request.Secret ?? "")))
    {
        return Api.Error(StatusCodes.Status401Unauthorized, "bad_credentials", "That account and secret do not match.");
    }

    // The name the player goes by now, for clan member lists.
    if (!string.IsNullOrWhiteSpace(request.Name))
    {
        account.Name = Api.CleanPlayerName(request.Name);
    }

    var now = DateTime.UtcNow;
    await db.Sessions.Where(s => s.ExpiresAt < now).ExecuteDeleteAsync();
    var token = Api.NewSecret();
    db.Sessions.Add(new Session { TokenHash = Api.Hash(token), AccountId = account.Id, ExpiresAt = now.AddMinutes(options.Value.SessionMinutes) });
    await db.SaveChangesAsync();
    return Results.Ok(new CreateSessionResponse(token, options.Value.SessionMinutes * 60));
});

app.MapGet("/v1/me", async (HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    return account is null ? Api.NotLoggedIn() : Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

// ---- Clans ----

app.MapPost("/v1/clans", async (FoundClanRequest request, HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }

    var name = ClanRules.CleanName(request.Name);
    var tag = ClanRules.CleanTag(request.Tag);
    if (!ClanRules.IsValidName(name) || !ClanRules.IsValidTag(tag))
    {
        return Api.Error(StatusCodes.Status400BadRequest, "bad_name", "That name or tag is too short.");
    }
    if (account.ClanId is not null)
    {
        return Api.Error(StatusCodes.Status409Conflict, "already_in_clan", "Leave your clan before founding another.");
    }

    var nameKey = ClanRules.NameKey(name);
    if (await db.Clans.AnyAsync(c => c.NameKey == nameKey))
    {
        return Api.Error(StatusCodes.Status409Conflict, "name_taken", "There is already a clan with that name.");
    }
    if (await db.Clans.AnyAsync(c => c.Tag == tag))
    {
        return Api.Error(StatusCodes.Status409Conflict, "tag_taken", "There is already a clan with that tag.");
    }

    await using var transaction = await db.Database.BeginTransactionAsync();

    // The charge is one statement that only succeeds if the balance covers it, so two requests
    // at once cannot both spend the same marks.
    var price = options.Value.ClanFoundingPrice;
    var charged = await db.Accounts
        .Where(a => a.Id == account.Id && a.ClanId == null && a.Marks >= price)
        .ExecuteUpdateAsync(set => set.SetProperty(a => a.Marks, a => a.Marks - price));
    if (charged == 0)
    {
        return Api.Error(StatusCodes.Status402PaymentRequired, "cannot_afford", "You do not have enough to found a clan.");
    }

    var now = DateTime.UtcNow;
    var clan = new Clan { Name = name, NameKey = nameKey, Tag = tag, InviteCode = ClanRules.NewInviteCode(), CreatedAt = now };
    db.Clans.Add(clan);
    db.Ledger.Add(new LedgerEntry { Id = Guid.NewGuid().ToString("N"), AccountId = account.Id, Delta = -price, Reason = "found_clan", At = now });
    try
    {
        await db.SaveChangesAsync();
    }
    catch (DbUpdateException)
    {
        // Somebody took the name or tag in the meantime. Nothing is committed, so nothing is charged.
        return Api.Error(StatusCodes.Status409Conflict, "name_taken", "There is already a clan with that name or tag.");
    }

    await db.Accounts.Where(a => a.Id == account.Id)
        .ExecuteUpdateAsync(set => set
            .SetProperty(a => a.ClanId, (long?)clan.Id)
            .SetProperty(a => a.IsClanFounder, true)
            .SetProperty(a => a.JoinedClanAt, (DateTime?)now));
    await transaction.CommitAsync();

    await db.Entry(account).ReloadAsync();
    return Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

app.MapPost("/v1/clans/join", async (JoinClanRequest request, HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }
    if (account.ClanId is not null)
    {
        return Api.Error(StatusCodes.Status409Conflict, "already_in_clan", "Leave your clan before joining another.");
    }

    var code = ClanRules.CleanInviteCode(request.InviteCode);
    var clan = code.Length == 0 ? null : await db.Clans.FirstOrDefaultAsync(c => c.InviteCode == code);
    if (clan is null)
    {
        return Api.Error(StatusCodes.Status404NotFound, "bad_invite", "That invite code is not in use.");
    }
    if (await db.Accounts.CountAsync(a => a.ClanId == clan.Id) >= options.Value.MaxClanMembers)
    {
        return Api.Error(StatusCodes.Status409Conflict, "clan_full", "That clan is full.");
    }

    account.ClanId = clan.Id;
    account.IsClanFounder = false;
    account.JoinedClanAt = DateTime.UtcNow;
    await db.SaveChangesAsync();
    return Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

app.MapPost("/v1/clans/leave", async (HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }
    if (account.ClanId is long clanId)
    {
        var wasFounder = account.IsClanFounder;
        account.ClanId = null;
        account.IsClanFounder = false;
        account.JoinedClanAt = null;

        if (wasFounder)
        {
            // The clan passes to whoever has been in it longest, or ends with its last member.
            var heir = await db.Accounts.Where(a => a.ClanId == clanId && a.Id != account.Id)
                .OrderBy(a => a.JoinedClanAt).ThenBy(a => a.Id).FirstOrDefaultAsync();
            if (heir is not null)
            {
                heir.IsClanFounder = true;
            }
            else if (await db.Clans.FindAsync(clanId) is { } clan)
            {
                db.Clans.Remove(clan);
            }
        }
        await db.SaveChangesAsync();
    }
    return Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

app.MapPost("/v1/clans/invite-code", async (HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }
    var clan = account.IsClanFounder && account.ClanId is long clanId ? await db.Clans.FindAsync(clanId) : null;
    if (clan is null)
    {
        return Api.Error(StatusCodes.Status403Forbidden, "not_founder", "Only the clan's founder can do that.");
    }

    clan.InviteCode = ClanRules.NewInviteCode();
    await db.SaveChangesAsync();
    return Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

app.MapPost("/v1/clans/kick", async (KickRequest request, HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }
    if (!account.IsClanFounder || account.ClanId is null)
    {
        return Api.Error(StatusCodes.Status403Forbidden, "not_founder", "Only the clan's founder can do that.");
    }

    var member = request.AccountId == account.Id ? null
        : await db.Accounts.FirstOrDefaultAsync(a => a.Id == request.AccountId && a.ClanId == account.ClanId);
    if (member is null)
    {
        return Api.Error(StatusCodes.Status404NotFound, "not_a_member", "That player is not one of your members.");
    }

    member.ClanId = null;
    member.IsClanFounder = false;
    member.JoinedClanAt = null;
    await db.SaveChangesAsync();
    return Results.Ok(await Api.DescribeMe(db, account, options.Value));
});

// ---- Joining a match ----

app.MapPost("/v1/tickets", async (HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    var account = await Api.GetAccount(http, db);
    if (account is null)
    {
        return Api.NotLoggedIn();
    }

    var now = DateTime.UtcNow;
    await db.Tickets.Where(t => t.ExpiresAt < now).ExecuteDeleteAsync();
    var ticket = Api.NewSecret();
    db.Tickets.Add(new Ticket { TicketHash = Api.Hash(ticket), AccountId = account.Id, ExpiresAt = now.AddSeconds(options.Value.TicketSeconds) });
    await db.SaveChangesAsync();
    return Results.Ok(new TicketResponse(ticket));
});

// ---- Match servers ----

app.MapPost("/v1/server/tickets/redeem", async (RedeemTicketRequest request, HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    if (!Api.IsServer(http, options.Value))
    {
        return Api.NotAServer();
    }

    // Deleting it is what redeems it: only one request can.
    var hash = Api.Hash(request.Ticket ?? "");
    var ticket = await db.Tickets.AsNoTracking().FirstOrDefaultAsync(t => t.TicketHash == hash);
    if (ticket is null || await db.Tickets.Where(t => t.TicketHash == hash).ExecuteDeleteAsync() == 0 || ticket.ExpiresAt < DateTime.UtcNow)
    {
        return Api.Error(StatusCodes.Status404NotFound, "bad_ticket", "That ticket is not valid.");
    }

    var account = await db.Accounts.FindAsync(ticket.AccountId);
    if (account is null)
    {
        return Api.Error(StatusCodes.Status404NotFound, "bad_ticket", "That ticket is not valid.");
    }
    var clan = account.ClanId is long clanId ? await db.Clans.FindAsync(clanId) : null;
    return Results.Ok(new RedeemTicketResponse(account.Id, account.Name, account.Marks,
        clan is null ? null : new PlayerClanResponse(clan.Id, clan.Name, clan.Tag)));
});

app.MapPost("/v1/server/wallets/adjust", async (AdjustWalletRequest request, HttpContext http, BackendDb db, IOptions<BackendOptions> options) =>
{
    if (!Api.IsServer(http, options.Value))
    {
        return Api.NotAServer();
    }
    if (string.IsNullOrWhiteSpace(request.Id) || request.Id.Length > 64)
    {
        return Api.Error(StatusCodes.Status400BadRequest, "bad_request", "A wallet change needs an id.");
    }

    await using var transaction = await db.Database.BeginTransactionAsync();
    var applied = false;
    if (!await db.Ledger.AnyAsync(e => e.Id == request.Id))
    {
        db.Ledger.Add(new LedgerEntry
        {
            Id = request.Id,
            AccountId = request.AccountId,
            Delta = request.Delta,
            Reason = Api.Cut((request.Reason ?? "").Trim(), 64),
            At = DateTime.UtcNow,
        });
        try
        {
            await db.SaveChangesAsync();
            applied = true;
        }
        catch (DbUpdateException)
        {
            // The same change arriving twice at once: the other request applies it.
        }
    }

    if (applied)
    {
        // One statement, so changes from two servers at once both count. A balance never
        // leaves 0..MaxBalance, whatever is reported.
        var delta = request.Delta;
        var max = options.Value.MaxBalance;
        var updated = await db.Accounts.Where(a => a.Id == request.AccountId)
            .ExecuteUpdateAsync(set => set.SetProperty(a => a.Marks,
                a => a.Marks + delta < 0 ? 0 : a.Marks + delta > max ? max : a.Marks + delta));
        if (updated == 0)
        {
            return Api.Error(StatusCodes.Status404NotFound, "no_account", "There is no such account.");
        }
        await transaction.CommitAsync();
    }

    var marks = await db.Accounts.AsNoTracking().Where(a => a.Id == request.AccountId).Select(a => (long?)a.Marks).FirstOrDefaultAsync();
    return marks is null
        ? Api.Error(StatusCodes.Status404NotFound, "no_account", "There is no such account.")
        : Results.Ok(new AdjustWalletResponse(marks.Value));
});

app.Run();

/// <summary>For the tests, which start the service in memory.</summary>
public partial class Program;

internal static class Api
{
    public const int MaxPlayerNameLength = 32;

    /// <summary>256 random bits, as text. Used for account secrets, session tokens and tickets.</summary>
    public static string NewSecret() => Convert.ToHexString(RandomNumberGenerator.GetBytes(32));

    /// <summary>These are long random values, so a plain hash is enough to keep the database from holding anything usable.</summary>
    public static string Hash(string value) => Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(value)));

    public static bool SameHash(string a, string b) =>
        CryptographicOperations.FixedTimeEquals(Encoding.UTF8.GetBytes(a), Encoding.UTF8.GetBytes(b));

    public static string Cut(string value, int length) => value.Length > length ? value[..length] : value;

    public static string CleanPlayerName(string? name)
    {
        var clean = Cut(new string((name ?? "").Where(c => !char.IsControl(c)).ToArray()).Trim(), MaxPlayerNameLength).TrimEnd();
        return clean.Length == 0 ? "Player" : clean;
    }

    public static IResult Error(int status, string code, string message) => Results.Json(new ErrorResponse(code, message), statusCode: status);

    public static IResult NotLoggedIn() => Error(StatusCodes.Status401Unauthorized, "not_logged_in", "Log in first.");

    public static IResult NotAServer() => Error(StatusCodes.Status401Unauthorized, "not_a_server", "Only a match server can do that.");

    /// <summary>The account the request's bearer token belongs to, or null.</summary>
    public static async Task<Account?> GetAccount(HttpContext http, BackendDb db)
    {
        var header = http.Request.Headers.Authorization.ToString();
        if (!header.StartsWith("Bearer ", StringComparison.OrdinalIgnoreCase))
        {
            return null;
        }

        var hash = Hash(header["Bearer ".Length..].Trim());
        var now = DateTime.UtcNow;
        var session = await db.Sessions.AsNoTracking().FirstOrDefaultAsync(s => s.TokenHash == hash && s.ExpiresAt > now);
        return session is null ? null : await db.Accounts.FindAsync(session.AccountId);
    }

    public static bool IsServer(HttpContext http, BackendOptions options) =>
        !string.IsNullOrEmpty(options.ServerKey) && SameHash(Hash(options.ServerKey), Hash(http.Request.Headers["X-Server-Key"].ToString()));

    public static async Task<MeResponse> DescribeMe(BackendDb db, Account account, BackendOptions options)
    {
        ClanResponse? clanResponse = null;
        if (account.ClanId is long clanId && await db.Clans.AsNoTracking().FirstOrDefaultAsync(c => c.Id == clanId) is { } clan)
        {
            var members = await db.Accounts.AsNoTracking().Where(a => a.ClanId == clanId)
                .OrderByDescending(a => a.IsClanFounder).ThenBy(a => a.JoinedClanAt).ThenBy(a => a.Id)
                .Select(a => new ClanMemberResponse(a.Id, a.Name, a.IsClanFounder ? "founder" : "member"))
                .ToListAsync();
            clanResponse = new ClanResponse(clan.Id, clan.Name, clan.Tag, account.IsClanFounder ? "founder" : "member",
                account.IsClanFounder ? clan.InviteCode : null, members);
        }
        return new MeResponse(account.Id, account.Name, account.Marks, options.ClanFoundingPrice, clanResponse);
    }
}
