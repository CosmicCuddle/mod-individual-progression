// CosmicCuddle: bind the reviewed earned evidence assertion to one operation.
// No producer, authority grant or runtime consumer. The existing legacy
// proof remains mandatory. Only the typed evidence builder can create this.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace IndividualProgressionEarnedAuthority
{
    struct EvidenceRead;
    namespace EvidencePredicate
    {
        class BoundAssertion;
        std::optional<BoundAssertion> Bind(std::uint64_t operation,std::uint32_t buyer,
            std::uint32_t account,std::uint32_t approvedVersion,
            std::vector<EvidenceRead> const& snapshot,bool single);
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
