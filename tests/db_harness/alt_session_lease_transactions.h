// Disposable DB only; no runtime player callers. These builders demonstrate
// durable claim/release, not complete production admission or takeover.
#pragma once

#include "DatabaseEnv.h"
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace AltSessionHarness
{
    using Acore::StringFormat;
    struct Owner
    {
        std::uint32_t guid;
        std::uint32_t account;
        std::string token; // 32 hex chars, unique per claim attempt
    };

    inline bool Valid(Owner const& o)
    {
        if (!o.guid || !o.account || o.token.size()!=32 ||
            o.token.find_first_not_of('0') == std::string::npos)
            return false;
        for (char c : o.token)
            if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')))
                return false;
        return true;
    }

    inline std::string ExactEpoch(Owner const& o)
    {
        if (!Valid(o)) throw std::invalid_argument("invalid lease owner");
        return StringFormat("SELECT epoch FROM harness_alt_lease_epoch WHERE guid={} AND account_id={} AND claim_token=UNHEX('{}')",
            o.guid,o.account,o.token);
    }

    inline std::string OwnedActive(Owner const& o, std::uint64_t revision)
    {
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_lease_active WHERE guid={} AND account_id={} AND epoch=({}) AND revision={})",
            o.guid,o.account,ExactEpoch(o),revision);
    }

    inline std::string ClearOperation(Owner const& o)
    {
        return StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})",o.guid);
    }

    inline void Assert(CharacterDatabaseTransaction& tx, Owner const& o, unsigned phase, std::string const& predicate)
    {
        if (!Valid(o)) throw std::invalid_argument("invalid lease owner");
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_assertion(claim_token,phase,ok)"
            " VALUES (UNHEX('{}'),{},IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0))",
            o.token,phase,predicate));
    }

    // Unique guid and epoch keys serialize competing claim transactions.
    // Existing lease or unresolved purchase refuses new login. Claim token
    // is retained forever in the fixture, even after lease release.
    inline CharacterDatabaseTransaction Claim(Owner const& o)
    {
        if (!Valid(o)) throw std::invalid_argument("invalid lease owner");
        auto tx = CharacterDatabase.BeginTransaction();
        Assert(tx,o,1,StringFormat("EXISTS (SELECT 1 FROM characters WHERE guid={} AND account={})"
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_active WHERE guid={}) AND {}",
            o.guid,o.account,o.guid,ClearOperation(o)));
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_epoch(guid,account_id,claim_token)"
            " VALUES ({},{},UNHEX('{}'))",o.guid,o.account,o.token));
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_active(guid,account_id,epoch,revision)"
            " SELECT guid,account_id,epoch,1 FROM harness_alt_lease_epoch WHERE claim_token=UNHEX('{}')",o.token));
        Assert(tx,o,2,OwnedActive(o,1)+" AND "+ClearOperation(o));
        return tx;
    }

    // Only after externally verified final save/drain and memory recovery.
    // No expiry, no implicit clearing of an unresolved operation. Exact
    // token and revision required. Record retirement in same transaction.
    inline CharacterDatabaseTransaction Release(Owner const& o, std::uint64_t revision)
    {
        if (!Valid(o) || !revision)
            throw std::invalid_argument("invalid lease release");
        auto tx = CharacterDatabase.BeginTransaction();
        // Lock by deleting exactly the old owner row; an active purchase
        // is a hard blocker. Check ROW_COUNT immediately, not postimage.
        tx->Append(StringFormat("DELETE FROM harness_alt_lease_active WHERE guid={} AND account_id={}"
            " AND epoch=({}) AND revision={} AND {}",o.guid,o.account,ExactEpoch(o),revision,ClearOperation(o)));
        // A direct assertion uses the previous statement's ROW_COUNT.
        // Do not insert another statement between DELETE and this check.
        Assert(tx,o,3,"ROW_COUNT()=1");
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_release(epoch,guid,account_id,final_revision)"
            " SELECT epoch,guid,account_id,{} FROM harness_alt_lease_epoch WHERE claim_token=UNHEX('{}')",
            revision,o.token));
        Assert(tx,o,4,StringFormat("NOT EXISTS (SELECT 1 FROM harness_alt_lease_active WHERE guid={})"
            " AND EXISTS (SELECT 1 FROM harness_alt_lease_release WHERE epoch=({}) AND guid={} AND account_id={} AND final_revision={})",
            o.guid,ExactEpoch(o),o.guid,o.account,revision));
        return tx;
    }
}
