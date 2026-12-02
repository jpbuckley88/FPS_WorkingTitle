using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using FPSBackend;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Mvc.Testing;
using Microsoft.Extensions.Configuration;

namespace FPSBackend.Tests;

/// <summary>The service in memory, on a database file of its own that is deleted afterwards.</summary>
public sealed class BackendFactory : WebApplicationFactory<Program>
{
    public const string ServerKey = "test-server-key";
    public const long FoundingPrice = 50_000;

    private readonly string databasePath = Path.Combine(Path.GetTempPath(), $"fpsbackend-test-{Guid.NewGuid():N}.db");

    protected override void ConfigureWebHost(IWebHostBuilder builder)
    {
        builder.UseEnvironment("Testing");
        builder.ConfigureAppConfiguration(config => config.AddInMemoryCollection(new Dictionary<string, string?>
        {
            ["ConnectionStrings:Backend"] = $"Data Source={databasePath};Pooling=False",
            ["Backend:ServerKey"] = ServerKey,
            ["Backend:StartingBalance"] = "5000",
            ["Backend:ClanFoundingPrice"] = FoundingPrice.ToString(),
            ["Backend:MaxClanMembers"] = "3",
            ["Backend:AccountsPerMinute"] = "100000",
        }));
    }

    protected override void Dispose(bool disposing)
    {
        base.Dispose(disposing);
        try { File.Delete(databasePath); } catch (IOException) { }
    }
}

public class BackendTests : IClassFixture<BackendFactory>
{
    private readonly BackendFactory factory;

    public BackendTests(BackendFactory factory) => this.factory = factory;

    /// <summary>A game client: makes an account and logs in.</summary>
    private sealed record Player(HttpClient Http, long AccountId, string Secret);

    private async Task<Player> NewPlayer(string name = "Ada")
    {
        var http = factory.CreateClient();
        var account = await Read<CreateAccountResponse>(await http.PostAsJsonAsync("/v1/accounts", new CreateAccountRequest(name)));
        var session = await Read<CreateSessionResponse>(await http.PostAsJsonAsync("/v1/sessions", new CreateSessionRequest(account.AccountId, account.Secret, name)));
        http.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", session.Token);
        return new Player(http, account.AccountId, account.Secret);
    }

    private HttpClient NewServer(string key = BackendFactory.ServerKey)
    {
        var http = factory.CreateClient();
        http.DefaultRequestHeaders.Add("X-Server-Key", key);
        return http;
    }

    private static async Task<T> Read<T>(HttpResponseMessage response)
    {
        Assert.True(response.IsSuccessStatusCode, $"{(int)response.StatusCode}: {await response.Content.ReadAsStringAsync()}");
        return (await response.Content.ReadFromJsonAsync<T>())!;
    }

    private static async Task AssertError(HttpResponseMessage response, HttpStatusCode status, string code)
    {
        Assert.Equal(status, response.StatusCode);
        Assert.Equal(code, (await response.Content.ReadFromJsonAsync<ErrorResponse>())!.Error);
    }

    private static async Task<MeResponse> Me(Player player) => await Read<MeResponse>(await player.Http.GetAsync("/v1/me"));

    private async Task<long> Pay(long accountId, long delta, string? id = null) =>
        (await Read<AdjustWalletResponse>(await NewServer().PostAsJsonAsync("/v1/server/wallets/adjust",
            new AdjustWalletRequest(id ?? Guid.NewGuid().ToString("N"), accountId, delta, "test")))).Marks;

    /// <summary>A player rich enough to found a clan, who has.</summary>
    private async Task<(Player Founder, MeResponse Me)> NewClan(string name, string tag)
    {
        var founder = await NewPlayer("Founder");
        await Pay(founder.AccountId, BackendFactory.FoundingPrice);
        var me = await Read<MeResponse>(await founder.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest(name, tag)));
        return (founder, me);
    }

    [Fact]
    public async Task ANewAccountHasTheStartingBalanceAndNoClan()
    {
        var player = await NewPlayer("  Ada\tLovelace  ");
        var me = await Me(player);
        Assert.Equal(player.AccountId, me.AccountId);
        Assert.Equal("AdaLovelace", me.Name);
        Assert.Equal(5000, me.Marks);
        Assert.Equal(BackendFactory.FoundingPrice, me.ClanFoundingPrice);
        Assert.Null(me.Clan);
    }

    [Fact]
    public async Task NothingWorksWithoutLoggingIn()
    {
        var http = factory.CreateClient();
        await AssertError(await http.GetAsync("/v1/me"), HttpStatusCode.Unauthorized, "not_logged_in");
        await AssertError(await http.PostAsync("/v1/tickets", null), HttpStatusCode.Unauthorized, "not_logged_in");
        await AssertError(await http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Iron Lanterns", "IRN")), HttpStatusCode.Unauthorized, "not_logged_in");

        http.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", "made-up");
        await AssertError(await http.GetAsync("/v1/me"), HttpStatusCode.Unauthorized, "not_logged_in");

        var player = await NewPlayer();
        await AssertError(await http.PostAsJsonAsync("/v1/sessions", new CreateSessionRequest(player.AccountId, "wrong", null)), HttpStatusCode.Unauthorized, "bad_credentials");
        await AssertError(await http.PostAsJsonAsync("/v1/sessions", new CreateSessionRequest(999_999, player.Secret, null)), HttpStatusCode.Unauthorized, "bad_credentials");
    }

    [Fact]
    public async Task FoundingAClanIsPaidFor()
    {
        var player = await NewPlayer();
        await AssertError(await player.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Paid For", "PAY")), HttpStatusCode.PaymentRequired, "cannot_afford");
        Assert.Equal(5000, (await Me(player)).Marks);
        Assert.Null((await Me(player)).Clan);

        await Pay(player.AccountId, BackendFactory.FoundingPrice);
        await AssertError(await player.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("!!", "PAY")), HttpStatusCode.BadRequest, "bad_name");
        await AssertError(await player.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Paid For", "-")), HttpStatusCode.BadRequest, "bad_name");
        Assert.Equal(5000 + BackendFactory.FoundingPrice, (await Me(player)).Marks);

        var me = await Read<MeResponse>(await player.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("  paid_   For! ", "pay9x")));
        Assert.Equal(5000, me.Marks);
        Assert.Equal("paid For", me.Clan!.Name);
        Assert.Equal("PAY9", me.Clan.Tag);
        Assert.Equal("founder", me.Clan.Role);
        Assert.Equal(ClanRules.InviteCodeLength, me.Clan.InviteCode!.Length);
        Assert.Equal(player.AccountId, Assert.Single(me.Clan.Members).AccountId);

        await Pay(player.AccountId, BackendFactory.FoundingPrice);
        await AssertError(await player.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Second Clan", "SEC")), HttpStatusCode.Conflict, "already_in_clan");
    }

    [Fact]
    public async Task ClanNamesAndTagsAreUnique()
    {
        await NewClan("Unique Name", "UNQ");
        var rival = await NewPlayer();
        await Pay(rival.AccountId, BackendFactory.FoundingPrice);
        await AssertError(await rival.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("UNIQUE name", "OTH")), HttpStatusCode.Conflict, "name_taken");
        await AssertError(await rival.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Other Name", "unq")), HttpStatusCode.Conflict, "tag_taken");
        Assert.Equal(5000 + BackendFactory.FoundingPrice, (await Me(rival)).Marks);
    }

    [Fact]
    public async Task JoiningIsByInviteCodeAndFree()
    {
        var (founder, clan) = await NewClan("Join Test", "JOIN");
        var code = clan.Clan!.InviteCode!;

        var member = await NewPlayer("Bea");
        await AssertError(await member.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest("NOTACODE1234")), HttpStatusCode.NotFound, "bad_invite");
        await AssertError(await member.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest("")), HttpStatusCode.NotFound, "bad_invite");

        // As a player might paste it.
        var me = await Read<MeResponse>(await member.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest($"  {code.ToLowerInvariant()[..6]}-{code.ToLowerInvariant()[6..]} ")));
        Assert.Equal(5000, me.Marks);
        Assert.Equal("member", me.Clan!.Role);
        Assert.Null(me.Clan.InviteCode);
        Assert.Equal(["Founder", "Bea"], me.Clan.Members.Select(m => m.Name));
        Assert.Equal(["founder", "member"], me.Clan.Members.Select(m => m.Role));

        await AssertError(await member.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)), HttpStatusCode.Conflict, "already_in_clan");

        // Three at most, in these tests.
        await Read<MeResponse>(await (await NewPlayer("Cy")).Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)));
        await AssertError(await (await NewPlayer("Di")).Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)), HttpStatusCode.Conflict, "clan_full");
        Assert.Equal(3, (await Me(founder)).Clan!.Members.Count);
    }

    [Fact]
    public async Task TheFounderCanChangeTheCodeAndKick()
    {
        var (founder, clan) = await NewClan("Kick Test", "KICK");
        var oldCode = clan.Clan!.InviteCode!;
        var member = await NewPlayer("Bea");
        await Read<MeResponse>(await member.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(oldCode)));

        await AssertError(await member.Http.PostAsync("/v1/clans/invite-code", null), HttpStatusCode.Forbidden, "not_founder");
        await AssertError(await member.Http.PostAsJsonAsync("/v1/clans/kick", new KickRequest(founder.AccountId)), HttpStatusCode.Forbidden, "not_founder");

        var newCode = (await Read<MeResponse>(await founder.Http.PostAsync("/v1/clans/invite-code", null))).Clan!.InviteCode!;
        Assert.NotEqual(oldCode, newCode);
        var late = await NewPlayer("Cy");
        await AssertError(await late.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(oldCode)), HttpStatusCode.NotFound, "bad_invite");

        await AssertError(await founder.Http.PostAsJsonAsync("/v1/clans/kick", new KickRequest(founder.AccountId)), HttpStatusCode.NotFound, "not_a_member");
        await AssertError(await founder.Http.PostAsJsonAsync("/v1/clans/kick", new KickRequest(late.AccountId)), HttpStatusCode.NotFound, "not_a_member");
        var afterKick = await Read<MeResponse>(await founder.Http.PostAsJsonAsync("/v1/clans/kick", new KickRequest(member.AccountId)));
        Assert.Single(afterKick.Clan!.Members);
        Assert.Null((await Me(member)).Clan);
    }

    [Fact]
    public async Task AClanOutlivesItsFounderButNotItsLastMember()
    {
        var (founder, clan) = await NewClan("Leave Test", "LEAV");
        var code = clan.Clan!.InviteCode!;
        var first = await NewPlayer("First");
        var second = await NewPlayer("Second");
        await Read<MeResponse>(await first.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)));
        await Read<MeResponse>(await second.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)));

        var left = await Read<MeResponse>(await founder.Http.PostAsync("/v1/clans/leave", null));
        Assert.Null(left.Clan);
        Assert.Equal(5000, left.Marks); // No refund.

        var heir = await Me(first);
        Assert.Equal("founder", heir.Clan!.Role);
        Assert.Equal(code, heir.Clan.InviteCode);
        Assert.Equal("member", (await Me(second)).Clan!.Role);

        await Read<MeResponse>(await second.Http.PostAsync("/v1/clans/leave", null));
        await Read<MeResponse>(await first.Http.PostAsync("/v1/clans/leave", null));
        await Read<MeResponse>(await first.Http.PostAsync("/v1/clans/leave", null)); // Leaving nothing is fine.

        // Gone: the code is dead and the name is free again.
        await AssertError(await second.Http.PostAsJsonAsync("/v1/clans/join", new JoinClanRequest(code)), HttpStatusCode.NotFound, "bad_invite");
        await Pay(second.AccountId, BackendFactory.FoundingPrice);
        Assert.Equal("LEAV", (await Read<MeResponse>(await second.Http.PostAsJsonAsync("/v1/clans", new FoundClanRequest("Leave Test", "LEAV")))).Clan!.Tag);
    }

    [Fact]
    public async Task ATicketTellsAMatchServerWhoThePlayerIsOnce()
    {
        var (founder, clan) = await NewClan("Ticket Test", "TKT");
        var ticket = (await Read<TicketResponse>(await founder.Http.PostAsync("/v1/tickets", null))).Ticket;

        // Only a match server may redeem one, and a player is not one.
        await AssertError(await founder.Http.PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest(ticket)), HttpStatusCode.Unauthorized, "not_a_server");
        await AssertError(await NewServer("wrong-key").PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest(ticket)), HttpStatusCode.Unauthorized, "not_a_server");

        var redeemed = await Read<RedeemTicketResponse>(await NewServer().PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest(ticket)));
        Assert.Equal(founder.AccountId, redeemed.AccountId);
        Assert.Equal("Founder", redeemed.Name);
        Assert.Equal(5000, redeemed.Marks);
        Assert.Equal(clan.Clan!.ClanId, redeemed.Clan!.ClanId);
        Assert.Equal("TKT", redeemed.Clan.Tag);

        await AssertError(await NewServer().PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest(ticket)), HttpStatusCode.NotFound, "bad_ticket");
        await AssertError(await NewServer().PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest("made-up")), HttpStatusCode.NotFound, "bad_ticket");

        var loner = await NewPlayer("Loner");
        var lonerTicket = (await Read<TicketResponse>(await loner.Http.PostAsync("/v1/tickets", null))).Ticket;
        Assert.Null((await Read<RedeemTicketResponse>(await NewServer().PostAsJsonAsync("/v1/server/tickets/redeem", new RedeemTicketRequest(lonerTicket)))).Clan);
    }

    [Fact]
    public async Task OnlyMatchServersChangeBalancesAndEachChangeCountsOnce()
    {
        var player = await NewPlayer();
        var change = new AdjustWalletRequest(Guid.NewGuid().ToString("N"), player.AccountId, 1_000_000, "cheat");
        await AssertError(await player.Http.PostAsJsonAsync("/v1/server/wallets/adjust", change), HttpStatusCode.Unauthorized, "not_a_server");
        await AssertError(await factory.CreateClient().PostAsJsonAsync("/v1/server/wallets/adjust", change), HttpStatusCode.Unauthorized, "not_a_server");
        Assert.Equal(5000, (await Me(player)).Marks);

        Assert.Equal(5150, await Pay(player.AccountId, 150));
        Assert.Equal(4550, await Pay(player.AccountId, -600, "deploy-1"));
        Assert.Equal(4550, await Pay(player.AccountId, -600, "deploy-1")); // A retry.
        Assert.Equal(0, await Pay(player.AccountId, -999_999));            // Never below nothing.
        Assert.Equal(1_000_000_000, await Pay(player.AccountId, 2_000_000_000));
        Assert.Equal(1_000_000_000, (await Me(player)).Marks);

        await AssertError(await NewServer().PostAsJsonAsync("/v1/server/wallets/adjust", new AdjustWalletRequest("", player.AccountId, 5, "x")), HttpStatusCode.BadRequest, "bad_request");
        await AssertError(await NewServer().PostAsJsonAsync("/v1/server/wallets/adjust", new AdjustWalletRequest("no-such-account", 999_999, 5, "x")), HttpStatusCode.NotFound, "no_account");
    }

    [Fact]
    public async Task ChangesAtTheSameTimeAllCount()
    {
        var player = await NewPlayer();
        await Task.WhenAll(Enumerable.Range(0, 20).Select(_ => Pay(player.AccountId, 100)));
        Assert.Equal(7000, (await Me(player)).Marks);
    }

    [Fact]
    public void ClanRulesMatchTheGame()
    {
        // The same cases as FPS.Clan.Rules in the game's tests.
        Assert.Equal("Iron Lanterns", ClanRules.CleanName("  Iron_   Lanterns!  "));
        Assert.Equal(ClanRules.MaxNameLength, ClanRules.CleanName("A name far too long to be a clan name").Length);
        Assert.Equal("IRN9", ClanRules.CleanTag(" i-rn9x "));
        Assert.True(ClanRules.IsValidName("Iron Lanterns"));
        Assert.False(ClanRules.IsValidName("Ab"));
        Assert.False(ClanRules.IsValidName("Iron-Lanterns"));
        Assert.False(ClanRules.IsValidTag("I"));
        Assert.False(ClanRules.IsValidTag("irn"));
        Assert.Equal("ABCDEF234567", ClanRules.CleanInviteCode(" abcdef-234567\n"));
    }
}
