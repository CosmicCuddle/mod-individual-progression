// CosmicCuddle: diagnostic persisted observations, NOT reference authority.
#pragma once
#include "IndividualProgressionReceiptPolicy.h"
#include <array>
#include <optional>
#include <string_view>
namespace IndividualProgressionAltObservation
{
    using U32=std::uint32_t;
    using U8=std::uint8_t;
    struct Row
    {
        bool present=false;
        bool exactJournal=false;
        std::string_view bytes{};
    };
    // Default IP route only; a custom boss/quest or a forced hidden marker
    // is not silently accepted as natural evidence.
    constexpr std::array<U32,19> Boss{{0,11502,301000,11583,0,0,15727,351019,0,
        15690,19622,0,22917,25315,15990,33288,34564,36597,39863}};
    constexpr U32 QuestBit(U32 id)
    {
        switch (id)
        {
            case 8743: return 1;
            case 108743: return 2;
            case 108744: return 4;
            case 10259: return 8;
            default: return 0;
        }
    }
    constexpr bool QuestForStage(U8 stage,U32 id)
    {
        return (stage==4 && (id==8743 || id==108743)) ||
            (stage==5 && id==108744) || (stage==8 && id==10259);
    }
    inline std::optional<U32> Decode(Row const& row,U32 account,bool quest,
        U32 markers,U32 questRewards)
    {
        if (!row.present)
            return row.bytes.empty() && !row.exactJournal ? std::optional<U32>{0} : std::nullopt;
        if (!row.exactJournal || !account || row.bytes.empty() || row.bytes.size()>220)
            return std::nullopt;
        auto rest=row.bytes;
        U32 observed=0;
        for (unsigned i=0;i<20;++i)
        {
            auto end=rest.find(' ');
            if (end==std::string_view::npos || !end) return std::nullopt;
            auto token=rest.substr(0,end);
            U32 value=0;
            if (!IndividualProgressionReceiptPolicy::DecimalUInt32(token,value) ||
                std::to_string(value)!=token || (i==0 && value!=1) ||
                (i==1 && value!=account)) return std::nullopt;
            if (i>=2 && value)
            {
                auto stage=static_cast<U8>(i-1);
                U32 bit=1u<<(stage-1);
                if (!(markers&bit) ||
                    (quest ? (!QuestForStage(stage,value) || !(questRewards&QuestBit(value)))
                           : Boss[stage]!=value))
                    return std::nullopt;
                observed|=bit;
            }
            rest.remove_prefix(end+1);
        }
        if (!rest.empty()) return std::nullopt;
        return observed;
    }
    inline std::optional<U8> Ceiling(Row const& boss,Row const& quest,U32 account,
        U32 markers,U32 questRewards)
    {
        if (markers>262143 || questRewards>15) return std::nullopt;
        auto b=Decode(boss,account,false,markers,questRewards);
        auto q=Decode(quest,account,true,markers,questRewards);
        if (!b || !q) return std::nullopt;
        auto mask=*b|*q;
        for (U8 stage=18;stage>0;--stage)
            if (mask&(1u<<(stage-1))) return stage;
        return U8(0);
    }
}
