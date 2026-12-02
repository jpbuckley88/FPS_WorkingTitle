namespace FPSBackend;

// The JSON the game and the match servers exchange with the back end. The game reads these
// into the structs in Backend/FPSBackendTypes.h; a field renamed here must be renamed there.

public class BackendOptions
{
    /// <summary>What a match server must send to redeem tickets and change balances. Empty = no server is accepted.</summary>
    public string ServerKey { get; set; } = "";

    public long StartingBalance { get; set; } = 5000;
    public long MaxBalance { get; set; } = 1_000_000_000;

    /// <summary>Heavy on purpose: dozens of matches' pay. Joining a clan is free.</summary>
    public long ClanFoundingPrice { get; set; } = 50_000;

    public int MaxClanMembers { get; set; } = 100;
    public int SessionMinutes { get; set; } = 720;
    public int TicketSeconds { get; set; } = 120;

    /// <summary>New accounts one address may make a minute.</summary>
    public int AccountsPerMinute { get; set; } = 10;
}

public record CreateAccountRequest(string? Name);
public record CreateAccountResponse(long AccountId, string Secret);

public record CreateSessionRequest(long AccountId, string? Secret, string? Name);
public record CreateSessionResponse(string Token, int ExpiresIn);

public record ClanMemberResponse(long AccountId, string Name, string Role);

/// <summary>InviteCode is only given to the founder.</summary>
public record ClanResponse(long ClanId, string Name, string Tag, string Role, string? InviteCode, List<ClanMemberResponse> Members);

public record MeResponse(long AccountId, string Name, long Marks, long ClanFoundingPrice, ClanResponse? Clan);

public record FoundClanRequest(string? Name, string? Tag);
public record JoinClanRequest(string? InviteCode);
public record KickRequest(long AccountId);

public record TicketResponse(string Ticket);

public record RedeemTicketRequest(string? Ticket);
public record PlayerClanResponse(long ClanId, string Name, string Tag);
public record RedeemTicketResponse(long AccountId, string Name, long Marks, PlayerClanResponse? Clan);

/// <summary>Id is made by the match server, once per change, and sent again unchanged on a retry.</summary>
public record AdjustWalletRequest(string? Id, long AccountId, long Delta, string? Reason);
public record AdjustWalletResponse(long Marks);

public record ErrorResponse(string Error, string Message);
