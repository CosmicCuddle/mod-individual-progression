// Test source only; owner has not authorized native compilation.
#include "../src/IndividualProgressionAltTravelPolicy.h"

using namespace IndividualProgressionAltTravel;

constexpr Visibility Valid(std::uint32_t entry)
{
    return {entry, 10, 10, Ownership::Confirmed, true, true, true, true};
}
constexpr Reference Ref{10, 20, 1, 1, 6, true};
static_assert(CostCopper == 500000);
static_assert(UsesExpectedSpawnScript(42,0));
static_assert(UsesExpectedSpawnScript(42,42)); // loaded inherited template script
static_assert(!UsesExpectedSpawnScript(42,43)); // different override
static_assert(!UsesExpectedSpawnScript(0,0));
static_assert(!UsesExpectedSpawnScript(0,42));
static_assert(MayUnphase(Valid(10583)));
static_assert(MayUnphase(Valid(16227)));
static_assert(MayUnphase(Valid(22931)));
static_assert(MayUnphase(Valid(37888)));
static_assert(MayUnphase(Valid(37915)));
static_assert(!MayUnphase(Valid(390011)));
static_assert(!MayUnphase({10583,10,20,Ownership::Confirmed,true,true,true,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Pending,true,true,true,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Unknown,true,true,true,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Confirmed,false,true,true,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Confirmed,true,false,true,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Confirmed,true,true,false,true}));
static_assert(!MayUnphase({10583,10,10,Ownership::Confirmed,true,true,true,false}));
static_assert(QualifiedReference(Ref));
static_assert(!QualifiedReference({10,10,1,1,7,true}));
static_assert(!QualifiedReference({10,20,1,2,7,true}));
static_assert(!QualifiedReference({10,20,1,1,5,true}));
static_assert(!QualifiedReference({10,20,1,1,7,false}));
static_assert(MayOffer(true,true,true,Ownership::Unowned,Ref,true));
static_assert(!MayOffer(false,true,true,Ownership::Unowned,Ref,true));
static_assert(!MayOffer(true,true,false,Ownership::Unowned,Ref,true));
static_assert(!MayOffer(true,true,true,Ownership::Confirmed,Ref,true));
static_assert(!MayOffer(true,true,true,Ownership::Pending,Ref,true));
static_assert(!MayOffer(true,true,true,Ownership::Unknown,Ref,true));
static_assert(!MayOffer(true,true,true,Ownership::Unowned,Ref,false));

int main() {}
