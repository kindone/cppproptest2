#pragma once

#include "proptest/Random.hpp"
#include "proptest/Shrinkable.hpp"
#include "proptest/std/exception.hpp"
#include "proptest/std/set.hpp"
#include "proptest/std/string.hpp"
#include "proptest/std/vector.hpp"

namespace proptest {
namespace util {

constexpr size_t kMaxDistinctGenerationAttempts = 1024;

/** Generate exactly targetSize values with distinct identities or fail explicitly. */
template <typename T, typename Identity, typename GeneratorFn, typename IdentityFn>
vector<Shrinkable<T>> generateDistinct(Random& rand,
                                       const GeneratorFn& generator,
                                       size_t targetSize,
                                       IdentityFn identity,
                                       const string& description)
{
    vector<Shrinkable<T>> values;
    values.reserve(targetSize);
    set<Identity> identities;

    for (size_t attempts = 0; attempts < kMaxDistinctGenerationAttempts && values.size() < targetSize; ++attempts) {
        auto candidate = generator(rand);
        if (!identities.insert(identity(candidate.getRef())).second)
            continue;
        values.push_back(candidate);
    }

    if (values.size() != targetSize) {
        throw runtime_error(__FILE__, __LINE__,
                            "could not generate " + to_string(targetSize) + " distinct " + description +
                                " after " + to_string(kMaxDistinctGenerationAttempts) + " attempts; found " +
                                to_string(values.size()));
    }

    return values;
}

} // namespace util
} // namespace proptest
