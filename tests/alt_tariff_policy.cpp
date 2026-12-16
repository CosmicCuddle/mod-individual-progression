// Test source only, not compiled or run.
#include "../src/IndividualProgressionAltTariffPolicy.h"
using namespace IndividualProgressionAltTariff;
static_assert(MakeQuote(0, 7, Kind::Complete)->subtotal == 31500000);
static_assert(MakeQuote(0, 7, Kind::Complete)->total == 36225000);
static_assert(MakeQuote(0, 5, Kind::Complete)->total == 16100000);
static_assert(MakeQuote(2, 7, Kind::Complete)->total == 32200000);
static_assert(MakeQuote(6, 7, Kind::Next)->total == 10000000);
static_assert(MakeQuote(2, 7, Kind::Next)->target == 3);
static_assert(MakeQuote(2, 7, Kind::Next)->total == 2500000);
static_assert(!MakeQuote(6, 7, Kind::Complete));
static_assert(!MakeQuote(0, 8, Kind::Next));
static_assert(!MakeQuote(7, 7, Kind::Next));
static_assert(!MakeQuote(5, 4, Kind::Complete));
static_assert(!MakeQuote(0, 0, Kind::Next));
static_assert(!MakeQuote(0, 7, static_cast<Kind>(99)));
static_assert(TbcCopper == 25000000 && WrathCopper == 75000000);
int main() {}
