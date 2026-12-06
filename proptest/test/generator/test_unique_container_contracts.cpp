/*
 * Contract:
 * - A set or map generator with a positive minimum size either produces that
 *   many distinct public entries or rejects an impossible request explicitly.
 * - A constant element/key generator cannot silently weaken the requested
 *   public cardinality or spin without a bounded outcome.
 *
 * Scope:
 * This file covers impossible distinct-element and distinct-key domains. It
 * does not measure generation-attempt counts, distribution quality, or valid
 * generator diversity.
 *
 * Helpers:
 * - The property generates replayable seeds and requested minimum sizes.
 * - The matrix supplies readable boundary witnesses for two, three, and four
 *   required distinct public entries.
 */

#include "proptest/proptest.hpp"
#include "proptest/generator/seed.hpp"
#include "proptest/test/gtest.hpp"
#include "proptest/test/test_profiles.hpp"

using namespace proptest;
using namespace proptest::testprofile;

TEST(UniqueContainerContracts, impossible_distinct_requests_fail_without_weakening_public_cardinality)
{
    const auto contract = [](Seed seed, size_t requiredSize) {
        Random rand(seed);
        const auto setGenerator = Arbi<set<int>>(gen::just(1), requiredSize, requiredSize);
        const auto mapGenerator = Arbi<map<int, int>>(
            {.keyGen = gen::just(1), .valueGen = gen::just(1), .minSize = requiredSize, .maxSize = requiredSize});

        bool setRejected = false;
        try {
            static_cast<void>(setGenerator(rand));
        } catch (const runtime_error&) {
            setRejected = true;
        }

        bool mapRejected = false;
        try {
            static_cast<void>(mapGenerator(rand));
        } catch (const runtime_error&) {
            mapRejected = true;
        }

        PROP_ASSERT(setRejected);
        PROP_ASSERT(mapRejected);
        return true;
    };

    EXPECT_TRUE(property(contract, gen::seed(), gen::interval<size_t>(2, 5))
                    .matrix({Seed(kCompatibilitySeed)}, {size_t{2}, size_t{3}, size_t{4}})
                    .setNumRuns(kContractRuns)
                    .forAll());
}
