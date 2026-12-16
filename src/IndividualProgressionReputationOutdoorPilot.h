// CosmicCuddle: narrow static outdoor reputation source evidence. Draft only.
#pragma once
#include <cstdint>
namespace IndividualProgressionReputationOutdoorPilot
{
enum class Team { Alliance, Horde, Other };
struct Row { std::uint32_t spawn, entry, zone; };
inline constexpr Row Rows[] = {
    {25082,18127,3521}, {25083,19402,3521}, {25084,19402,3521}, {25085,19402,3521},
    {72753,18037,3518}, {72754,18037,3518}, {72755,18065,3518}, {72756,18037,3518},
    {72757,18037,3518}, {72758,18037,3518}, {72759,18037,3518}, {72760,18037,3518},
    {72761,18037,3518}, {72762,18037,3518}, {72763,18065,3518}, {72764,18065,3518},
    {72765,18065,3518}, {72766,18065,3518}, {72767,18065,3518}, {72768,18065,3518},
    {106855,17136,3518}, {106856,17137,3518}, {106857,17137,3518}, {106858,17137,3518},
    {106859,17137,3518}, {106860,17137,3518}, {106861,17137,3518}, {106862,17137,3518},
    {106863,17136,3518}, {106864,17136,3518}, {106865,17136,3518}, {106866,17137,3518},
    {106867,17136,3518}, {106868,17136,3518}, {106869,17137,3518}, {106870,17137,3518},
    {106871,17137,3518}
};
// Additional exact archive identities with zero archived zone IDs. The expected
// zone is conditional on BOTH actual victim and live spawn terrain lookups.
struct Range { std::uint32_t first, last, entry, zone; };
inline constexpr Range AdditionalRanges[] = {
    {60090,60109,17136,3518}, {60110,60128,17137,3518},
    {63744,63768,18037,3518}, {63885,63909,18065,3518},
    {64432,64440,18127,3521}, {69272,69293,19402,3521}
};
// Reviewed ordinary static identities. Both native zone lookups must agree.
struct FactionRange { std::uint32_t first, last, entry, zone, alliance, horde; };
inline constexpr FactionRange OrdinaryRanges[] = {
    {60048,60068,17134,3518,978,941},
    {60129,60152,17138,3518,978,941},
    {28647,28648,17148,3518,978,941},
    {28650,28653,17148,3518,978,941},
    {60223,60255,17148,3518,978,941},
    {63871,63884,18064,3518,978,941},
    {65715,65720,18352,3518,978,941},
    {64369,64403,18124,3521,970,0},
    {64404,64431,18125,3521,970,0},
    {64841,64851,18136,3521,970,0},
    {64852,64864,18137,3521,970,0},
    {63983,63996,18088,3521,942,0},
    {140711,140715,18088,3521,942,0},
    {69327,69397,19414,3483,946,947},
};
// Custom Totem of Kar'dash static village spawns, not temporary escort attackers.
inline constexpr FactionRange MurkbloodRanges[] = {
    {670421,670439,18203,3518,978,941},
    {670441,670478,18207,3518,978,941},
};
// Additional reviewed static sources; both native terrain lookups remain mandatory.
inline constexpr FactionRange FurtherOrdinaryRanges[] = {
    {58162,58199,16867,3483,946,947},
    {58200,58216,16870,3483,946,947},
    {60069,60089,17135,3518,978,941},
    {60198,60209,17146,3518,978,941},
    {213226,213226,17146,3518,978,941},
    {213228,213228,17146,3518,978,941},
    {213230,213230,17146,3518,978,941},
    {213232,213232,17146,3518,978,941},
    {213234,213234,17146,3518,978,941},
    {63970,63982,18087,3521,942,0},
    {65530,65545,18260,3518,978,941},
    {65573,65573,18282,3521,970,0},
    {65805,65805,18413,3518,978,941},
    {69309,69319,19411,3483,946,947},
    {69444,69463,19422,3483,946,947},
    {70588,70610,19734,3521,970,0},
};
// Reviewed Zangarmarsh linked-combat static sources; native AI is unchanged.
inline constexpr FactionRange LinkedCombatRanges[] = {
    {63950,63969,18086,3521,942,0},
    {63997,64047,18089,3521,942,0},
    {64262,64300,18122,3521,942,0},
    {64301,64368,18123,3521,942,0},
    {140716,140716,18123,3521,942,0},
    {71083,71104,19946,3521,942,0},
    {71536,71566,20088,3521,942,0},
};
// Reviewed remaining aura-free static sources. Native conditions and AI are unchanged.
inline constexpr FactionRange AdditionalStaticRanges[] = {
    {58272,58276,16878,3483,946,947},
    {58279,58299,16878,3483,946,947},
    {670401,670418,18202,3518,978,941},
    {84445,84445,18204,3518,0,941},
    {670481,670484,18211,3518,978,941},
    {65506,65511,18238,3518,978,941},
    {66911,66918,18658,3518,978,941},
    {69320,69326,19413,3483,946,947},
    {69897,69906,19519,3521,970,0},
};
// Reviewed ordinary combat-aura and dialogue sources; native effects remain unchanged.
inline constexpr FactionRange FinalOrdinaryRanges[] = {
    {28654,28657,17147,3518,978,941},
    {60210,60222,17147,3518,978,941},
    {213225,213225,17147,3518,978,941},
    {213227,213227,17147,3518,978,941},
    {213229,213229,17147,3518,978,941},
    {213231,213231,17147,3518,978,941},
    {213233,213233,17147,3518,978,941},
    {65675,65679,18340,3521,942,0},
    {65847,65847,18440,3518,978,941},
    {69398,69404,19415,3483,946,947},
    {71105,71124,19947,3521,942,0},
    {71567,71580,20089,3521,942,0},
};
// Reviewed Skyguard static sources without special template/spawn auras.
inline constexpr FactionRange SkyguardOrdinaryRanges[] = {
    {671001,671012,21644,3519,1031,0},
    {671013,671032,21649,3519,1031,0},
    {671033,671051,21650,3519,1031,0},
    {75613,75639,21652,3519,1031,0},
    {671082,671129,21728,3519,1031,0},
    {671192,671221,21804,3519,1031,0},
    {671222,671260,21911,3519,1031,0},
    {76677,76697,21912,3519,1031,0},
    {76774,76794,21985,3519,1031,0},
    {671261,671264,23029,3519,1031,0},
    {671265,671282,23051,3519,1031,0},
};
// Special visibility sources are not ordinary matches. Preserve the native
// KillRewarder eligibility (including group credit), rather than impose a new
// recipient elixir/aura rule. Identity alone is never sufficient.
inline constexpr FactionRange SkyguardSpecialRanges[] = {
    {671052,671081,21651,3519,1031,0},
    {671135,671151,21763,3519,1031,0},
    {671152,671191,21787,3519,1031,0},
    {27475,27475,23066,3519,1031,0},
    {75590,75590,23067,3519,1031,0},
    {28405,28405,23068,3519,1031,0},
};
constexpr bool MatchesSpecialSkyguard(std::uint32_t spawn, std::uint32_t entry,
    std::uint32_t zone, std::uint32_t faction, Team team)
{
    if ((team != Team::Alliance && team != Team::Horde) || faction != 1031 || zone != 3519)
        return false;
    for (auto const& range : SkyguardSpecialRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry)
            return true;
    return false;
}
constexpr bool MatchesWithNativeCredit(std::uint32_t spawn, std::uint32_t entry,
    std::uint32_t zone, std::uint32_t faction, Team team, bool nativeCredit);
// Match identity and intended native faction slot only. Caller must establish
// real static victim, native zone/phase/map, live reward row, stage and entitlement.
constexpr bool Matches(std::uint32_t spawn, std::uint32_t entry, std::uint32_t zone,
    std::uint32_t faction, Team team)
{
    if (team != Team::Alliance && team != Team::Horde)
        return false;
    for (auto const& row : Rows)
        if (row.spawn == spawn && row.entry == entry && row.zone == zone)
            return zone == 3521 ? faction == 970 :
                faction == (team == Team::Alliance ? 978u : 941u);
    for (auto const& range : AdditionalRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return zone == 3521 ? faction == 970 :
                faction == (team == Team::Alliance ? 978u : 941u);
    for (auto const& range : OrdinaryRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction != 0 && faction == (team == Team::Horde && range.horde ? range.horde : range.alliance);
    for (auto const& range : MurkbloodRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction == (team == Team::Alliance ? range.alliance : range.horde);
    for (auto const& range : FurtherOrdinaryRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction != 0 && faction == (team == Team::Horde && range.horde ? range.horde : range.alliance);
    for (auto const& range : LinkedCombatRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction == 942;
    for (auto const& range : AdditionalStaticRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction != 0 && faction == (team == Team::Horde && range.horde ? range.horde : range.alliance);
    for (auto const& range : FinalOrdinaryRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction != 0 && faction == (team == Team::Horde && range.horde ? range.horde : range.alliance);
    for (auto const& range : SkyguardOrdinaryRanges)
        if (spawn >= range.first && spawn <= range.last && entry == range.entry && zone == range.zone)
            return faction == 1031;
    return false;
}
constexpr bool MatchesWithNativeCredit(std::uint32_t spawn, std::uint32_t entry,
    std::uint32_t zone, std::uint32_t faction, Team team, bool nativeCredit)
{
    return Matches(spawn, entry, zone, faction, team) ||
        (nativeCredit && MatchesSpecialSkyguard(spawn, entry, zone, faction, team));
}
// Native adapter establishes these facts from the original victim and live spawn.
struct Facts
{
    std::uint32_t spawn, entry, zone, spawnZone, faction, map, instance, difficulty;
    Team team;
    bool direct, worldMap, exactStatic, phaseCompatible, nativePositiveSlot, stage8;
    bool nativeKillCredit = false;
};
constexpr bool Eligible(Facts const& f)
{
    return f.map == 530 && f.instance == 0 && f.difficulty == 0 &&
        f.direct && f.worldMap && f.exactStatic && f.phaseCompatible &&
        f.nativePositiveSlot && f.stage8 && f.zone != 0 && f.zone == f.spawnZone &&
        MatchesWithNativeCredit(f.spawn, f.entry, f.zone, f.faction, f.team, f.nativeKillCredit);
}
}
