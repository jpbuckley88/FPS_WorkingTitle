using Microsoft.EntityFrameworkCore;

namespace FPSBackend;

public class Account
{
    public long Id { get; set; }
    public string Name { get; set; } = "";

    /// <summary>SHA-256 of the secret the game keeps in the player's profile. The secret itself is never stored.</summary>
    public string SecretHash { get; set; } = "";

    public long Marks { get; set; }
    public long? ClanId { get; set; }
    public bool IsClanFounder { get; set; }
    public DateTime? JoinedClanAt { get; set; }
    public DateTime CreatedAt { get; set; }
}

public class Clan
{
    public long Id { get; set; }
    public string Name { get; set; } = "";

    /// <summary>The name in capitals, unique, so two clans cannot differ only by case.</summary>
    public string NameKey { get; set; } = "";

    public string Tag { get; set; } = "";

    /// <summary>The current code. Making a new one stops the old one working.</summary>
    public string InviteCode { get; set; } = "";

    public DateTime CreatedAt { get; set; }
}

/// <summary>A logged-in game client. Keyed by the hash of its bearer token.</summary>
public class Session
{
    public string TokenHash { get; set; } = "";
    public long AccountId { get; set; }
    public DateTime ExpiresAt { get; set; }
}

/// <summary>Proof of who a player is, for one match server to redeem once.</summary>
public class Ticket
{
    public string TicketHash { get; set; } = "";
    public long AccountId { get; set; }
    public DateTime ExpiresAt { get; set; }
}

/// <summary>Every change to a balance. The id comes from whoever asked, so a repeated request is applied once.</summary>
public class LedgerEntry
{
    public string Id { get; set; } = "";
    public long AccountId { get; set; }
    public long Delta { get; set; }
    public string Reason { get; set; } = "";
    public DateTime At { get; set; }
}

public class BackendDb(DbContextOptions<BackendDb> options) : DbContext(options)
{
    public DbSet<Account> Accounts => Set<Account>();
    public DbSet<Clan> Clans => Set<Clan>();
    public DbSet<Session> Sessions => Set<Session>();
    public DbSet<Ticket> Tickets => Set<Ticket>();
    public DbSet<LedgerEntry> Ledger => Set<LedgerEntry>();

    protected override void OnModelCreating(ModelBuilder model)
    {
        model.Entity<Account>().HasIndex(a => a.ClanId);
        model.Entity<Clan>().HasIndex(c => c.NameKey).IsUnique();
        model.Entity<Clan>().HasIndex(c => c.Tag).IsUnique();
        model.Entity<Clan>().HasIndex(c => c.InviteCode).IsUnique();
        model.Entity<Session>().HasKey(s => s.TokenHash);
        model.Entity<Ticket>().HasKey(t => t.TicketHash);
        model.Entity<LedgerEntry>().HasKey(e => e.Id);
        model.Entity<LedgerEntry>().HasIndex(e => e.AccountId);
    }
}
