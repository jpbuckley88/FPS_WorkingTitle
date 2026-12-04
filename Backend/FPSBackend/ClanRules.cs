using System.Security.Cryptography;
using System.Text;

namespace FPSBackend;

/// <summary>
/// What a clan may be called. The game has the same rules (FFPSClanRules in Clan/FPSClan.h) so
/// its menus can grey out a name before asking; this copy is the one that decides.
/// </summary>
public static class ClanRules
{
    public const int MinNameLength = 3;
    public const int MaxNameLength = 24;
    public const int MinTagLength = 2;
    public const int MaxTagLength = 4;
    public const int InviteCodeLength = 12;

    // No 0/O or 1/I/L: the code is read out and typed in.
    private const string InviteAlphabet = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";

    /// <summary>Letters, digits and single spaces, trimmed and cut to MaxNameLength.</summary>
    public static string CleanName(string? name)
    {
        var clean = new StringBuilder();
        foreach (var c in name ?? "")
        {
            if (char.IsLetterOrDigit(c))
            {
                clean.Append(c);
            }
            else if (char.IsWhiteSpace(c) && clean.Length > 0 && clean[^1] != ' ')
            {
                clean.Append(' ');
            }
        }
        var cut = clean.Length > MaxNameLength ? clean.ToString(0, MaxNameLength) : clean.ToString();
        return cut.TrimEnd();
    }

    /// <summary>Letters and digits in capitals, cut to MaxTagLength.</summary>
    public static string CleanTag(string? tag)
    {
        var clean = new StringBuilder();
        foreach (var c in tag ?? "")
        {
            if (char.IsLetterOrDigit(c))
            {
                clean.Append(char.ToUpperInvariant(c));
            }
        }
        return clean.Length > MaxTagLength ? clean.ToString(0, MaxTagLength) : clean.ToString();
    }

    public static bool IsValidName(string name) => name.Length >= MinNameLength && name == CleanName(name);

    public static bool IsValidTag(string tag) => tag.Length >= MinTagLength && tag == CleanTag(tag);

    /// <summary>Two names that differ only by case are the same name.</summary>
    public static string NameKey(string name) => name.ToUpperInvariant();

    /// <summary>What a player typed or pasted as an invite code, as it would have been issued.</summary>
    public static string CleanInviteCode(string? code) =>
        new string((code ?? "").Where(char.IsLetterOrDigit).Select(char.ToUpperInvariant).ToArray());

    public static string NewInviteCode() => RandomNumberGenerator.GetString(InviteAlphabet, InviteCodeLength);
}
