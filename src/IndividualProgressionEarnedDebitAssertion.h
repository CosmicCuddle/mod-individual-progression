// CosmicCuddle: bind the reviewed earned evidence assertion to one operation.
// No producer, authority grant or runtime consumer. The existing legacy
// proof remains mandatory. Only the typed evidence builder can create this.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace IndividualProgressionForwardOffer { class Inputs; }

namespace IndividualProgressionEarnedAuthority
{
    struct EvidenceRead;
    namespace Forward::Sql { struct Snapshot; }
    namespace EvidencePredicate
    {
        class BoundAssertion;
        std::optional<BoundAssertion> Bind(std::uint64_t operation,std::uint32_t buyer,
            std::uint32_t account,std::uint32_t approvedVersion,
            std::vector<EvidenceRead> const& snapshot,bool single);
        // Complete account forward evidence, even for an expansion purchase.
        // This binds an exact preimage only; it is not entitlement authority.
        std::optional<BoundAssertion> BindForward(std::uint64_t operation,std::uint32_t buyer,
            std::uint32_t account,std::uint32_t policy,std::uint32_t baseline,
            Forward::Sql::Snapshot const& snapshot,bool single);
        std::optional<BoundAssertion> BindForwardOffer(std::uint64_t operation,std::uint32_t buyer,
            std::uint32_t account,std::uint32_t policy,std::uint32_t baseline,
            Forward::Sql::Snapshot const& snapshot,IndividualProgressionForwardOffer::Inputs const& inputs,bool single);
        class BoundAssertion final
        {
            std::uint64_t _operation;
            std::uint32_t _buyer,_account;
            bool _single;
            std::string _predicate;
            BoundAssertion(std::uint64_t operation,std::uint32_t buyer,std::uint32_t account,
                bool single,std::string predicate)
                : _operation(operation),_buyer(buyer),_account(account),
                  _single(single),_predicate(std::move(predicate)) {}
            friend std::optional<BoundAssertion> Bind(std::uint64_t,std::uint32_t,std::uint32_t,
                std::uint32_t,std::vector<EvidenceRead> const&,bool);
            friend std::optional<BoundAssertion> BindForward(std::uint64_t,std::uint32_t,std::uint32_t,
                std::uint32_t,std::uint32_t,Forward::Sql::Snapshot const&,bool);
            friend std::optional<BoundAssertion> BindForwardOffer(std::uint64_t,std::uint32_t,std::uint32_t,
                std::uint32_t,std::uint32_t,Forward::Sql::Snapshot const&,IndividualProgressionForwardOffer::Inputs const&,bool);
        public:
            [[nodiscard]] std::string For(std::uint64_t operation,std::uint32_t buyer,
                std::uint32_t account,bool single) const
            {
                if (!operation || _operation!=operation || _buyer!=buyer ||
                    _account!=account || _single!=single || _predicate.empty())
                    return " AND 0";
                return " AND ("+_predicate+")";
            }
        };
    }
}
