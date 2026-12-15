// CosmicCuddle: REP Balance & Gates, isolated policy draft.
// Not registered with ScriptMgr. Evidence must be resolved before activation.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationPolicy
{
using Id = std::uint32_t;
constexpr std::array<Id, 8> OriginalCities{47,54,68,69,72,76,81,530};
constexpr std::array<Id, 22> Tbc{911,922,930,932,933,934,935,941,942,946,947,967,970,978,989,990,1011,1012,1015,1031,1038,1077};
constexpr std::array<Id, 19> Wrath{1037,1050,1052,1064,1067,1068,1073,1085,1090,1091,1094,1098,1104,1105,1106,1119,1124,1126,1156};
constexpr std::array<Id, 26> VanillaNonCity{21,59,70,87,92,93,169,270,349,369,470,509,510,529,576,577,589,609,729,730,749,809,889,890,909,910};
constexpr std::array<Id, 10> Profession{46,83,86,289,549,550,551,569,570,571};
template <std::size_t N> constexpr bool Contains(std::array<Id,N> const& ids, Id f)
{
    for (auto id : ids)
        if (id == f)
            return true;
    return false;
}
constexpr bool City(Id f) { return Contains(OriginalCities, f) || f == 911 || f == 930; }
enum class Race { Other, BloodElf, Draenei };
enum class Era { Unknown, Vanilla, Tbc, Wrath };
enum class Route { Unknown, Ordinary, EarlyOwnCity, PreRaid, Hyjal, BlackTemple, IslandSunwell, Tournament, Icc, ExplicitException };
enum class Kind { Unknown, Quest, Creature, Spell, AccountSharing, BotSeed, Administrative };
enum class Verdict { Allow, Block, Review };
struct Access
{
    bool enabled = false;
    bool verified = false;
    unsigned stage = 0;
    Race race = Race::Other;
};
struct Evidence
{
    bool bound = false;
    bool eligible = false;
    bool earlyRaceAuthorized = false;
    bool specialFactionReviewed = false;
    Era era = Era::Unknown;
    Route route = Route::Unknown;
    unsigned minimum = 0;
    unsigned exceptionMinimum = 0;
};
struct Reward
{
    Id primary = 0;
    Id destination = 0;
    Kind kind = Kind::Unknown;
    bool incremental = true;
    bool spillover = false;
    bool greyQuest = false;
    double delta = 0;
};
struct Trial
{
    bool balance = false;
    double cityQuestRate = 0.75;
};
struct Decision { Verdict verdict; double rate; };
constexpr Decision Evaluate(Access const& p, Reward const& r, Evidence const& e, Trial trial)
{
    constexpr Decision allow{Verdict::Allow, 1.0};
    constexpr Decision block{Verdict::Block, 0.0};
    constexpr Decision review{Verdict::Review, 0.0};
    if (!p.enabled || r.delta <= 0)
        return allow; // independent legitimate losses, native no-op
    // Factory seeds must not fall through to the ordinary Vanilla/neutral rules.
    // The native resolver supplies bound proof only for a valid direct Honored seed.
    if (r.kind == Kind::BotSeed &&
        (!e.bound || !e.eligible || r.incremental || r.spillover || r.primary != r.destination ||
         e.era != Era::Tbc || e.route != Route::Ordinary || e.minimum != 8 ||
         !(r.destination == 1011 || r.destination == 942 || r.destination == 989 ||
           r.destination == 935 || r.destination == 946 || r.destination == 947)))
        return block;
    if (r.spillover && City(r.destination))
        return block;
    if (r.spillover && City(r.primary))
        return review; // outgoing non-city/umbrella pending review
    // The Classic umbrella factions are not capital cities. Preserve native
    // direct quest and spell gains; child city legs still pass the spillover gate.
    if ((r.destination == 67 || r.destination == 469) &&
        r.primary == r.destination && r.incremental && !r.spillover &&
        (r.kind == Kind::Quest || r.kind == Kind::Spell))
        return allow;
    bool const tbc = Contains(Tbc, r.destination);
    bool const wrath = Contains(Wrath, r.destination);
    if (tbc || wrath)
    {
        if (!p.verified || p.stage > 18)
            return block;
        bool const own = (p.race == Race::BloodElf && r.destination == 911) ||
                         (p.race == Race::Draenei && r.destination == 930);
        bool const early = p.stage < 8 && own && e.bound && e.eligible &&
            e.earlyRaceAuthorized && e.route == Route::EarlyOwnCity &&
            (e.era == Era::Vanilla || e.era == Era::Tbc) &&
            (r.kind == Kind::Quest || r.kind == Kind::Creature || r.kind == Kind::Spell);
        if (p.stage < (wrath ? 13u : 8u) && !early)
            return block;
        if (!e.bound || !e.eligible || e.era == Era::Unknown || e.route == Route::Unknown || r.kind == Kind::Unknown)
            return block;
        if (e.minimum > 18 || p.stage < e.minimum)
            return block;
        if (!early)
        {
            if (e.era == Era::Vanilla || (wrath && e.era != Era::Wrath))
                return block;
            unsigned required = wrath ? 13 : 8;
            switch (r.destination)
            {
                case 990: case 1012:
                    if (e.route == Route::PreRaid) required = 8;
                    else if ((r.destination == 990 && e.route == Route::Hyjal) ||
                             (r.destination == 1012 && e.route == Route::BlackTemple)) required = 10;
                    else return block;
                    break;
                case 1077:
                    if (e.route == Route::IslandSunwell) required = 12;
                    else if (e.route == Route::ExplicitException && e.exceptionMinimum >= 8 && e.exceptionMinimum <= 18)
                        required = e.exceptionMinimum;
                    else return block;
                    break;
                case 1094: case 1124:
                    if (e.route == Route::Tournament) required = 15;
                    else if (e.route != Route::Ordinary) return block;
                    break;
                case 1156:
                    if (e.route == Route::Icc) required = 16;
                    else if (e.route == Route::ExplicitException && e.exceptionMinimum >= 13 && e.exceptionMinimum <= 18)
                        required = e.exceptionMinimum;
                    else return block;
                    break;
                default:
                    if (e.route != Route::Ordinary && !(own && e.route == Route::EarlyOwnCity && e.era == Era::Tbc))
                        return block;
            }
            if (e.era == Era::Wrath && required < 13)
                required = 13;
            if (p.stage < required)
                return block;
        }
    }
    else if (!City(r.destination) && !Contains(VanillaNonCity, r.destination) && !Contains(Profession, r.destination))
        return e.bound && e.eligible && e.specialFactionReviewed ? allow : review;
    if (!trial.balance || !City(r.destination) || r.spillover)
        return allow;
    double rate = 1.0;
    if (r.kind == Kind::Creature)
        rate = 0.75;
    else if (r.kind == Kind::Quest)
    {
        if (r.greyQuest && Contains(OriginalCities, r.destination))
        {
            if (!e.bound || !e.eligible || e.era == Era::Unknown)
                return review; // do not guess a grey quest's origin era
            if (e.era == Era::Vanilla)
                rate = 0.50;
        }
        if (rate == 1.0)
            rate = trial.cityQuestRate >= 0.0 && trial.cityQuestRate <= 1.0 ? trial.cityQuestRate : 0.75;
    }
    if (!r.incremental && rate != 1.0)
        return review; // never multiply absolute standing targets
    return {Verdict::Allow, rate};
}
}
