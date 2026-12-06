/*
 * Contract:
 * - Integral shrink trees preserve the root value and only move candidates
 *   toward zero without crossing to the opposite sign.
 * - Shrinkable::filter() removes rejected values at every traversed depth.
 * - Shrinkable::map() transforms every shrink-tree value while preserving the
 *   traversal shape of the original tree.
 * - List-like membership shrinking respects minimum size and does not expose
 *   duplicate vectors in the traversed tree.
 * - concatStatic() adds a fallback candidate at the current shrink level, while
 *   andThenStatic() appends fallback candidates below existing leaves.
 *
 * Scope:
 * This file covers structural shrink-tree invariants that are stable across
 * formatting changes. It does not assert exact serialized tree text, floating
 * point shrink strategy, tuple/pair formatting, or shrink retry behavior.
 *
 * Helpers:
 * - collectPreorderValues() walks a bounded preorder traversal and records the
 *   values exposed by a shrink tree.
 * - collectDirectChildren() records only the first shrink level under a root.
 * - makeIntegerVectorShrinkable() builds a vector shrinkable from integral
 *   element shrinkables so list-like shrink contracts can be checked directly.
 */

#include "proptest/proptest.hpp"
#include "proptest/shrinker/integral.hpp"
#include "proptest/shrinker/shrinkers.hpp"
#include "proptest/std/algorithm.hpp"
#include "proptest/std/math.hpp"
#include "proptest/test/gtest.hpp"
#include "proptest/test/test_profiles.hpp"
#include "proptest/test/testutil.hpp"

#include <algorithm>
#include <cstdlib>
#include <set>

using namespace proptest;
using namespace proptest::testprofile;

namespace {

template <typename T>
vector<T> collectPreorderValues(const Shrinkable<T>& root)
{
    vector<T> values;
    vector<Shrinkable<T>> pending{root};

    for (size_t index = 0; index < pending.size() && values.size() < kShrinkTraversalLimit; ++index) {
        const Shrinkable<T> current = pending[index];
        values.push_back(current.getRef());

        auto shrinks = current.getShrinks();
        for (auto itr = shrinks.template iterator<typename Shrinkable<T>::StreamElementType>();
             itr.hasNext() && pending.size() < kShrinkTraversalLimit;) {
            pending.push_back(itr.next());
        }
    }

    return values;
}

template <typename T>
vector<T> collectDirectChildren(const Shrinkable<T>& root)
{
    vector<T> values;
    auto shrinks = root.getShrinks();
    for (auto itr = shrinks.template iterator<typename Shrinkable<T>::StreamElementType>(); itr.hasNext();) {
        Shrinkable<T> child = itr.next();
        values.push_back(child.getRef());
    }
    return values;
}

Shrinkable<vector<int>> makeIntegerVectorShrinkable(const vector<int>& values, size_t minSize)
{
    Shrinkable<vector<ShrinkableBase>> base = make_shrinkable<vector<ShrinkableBase>>();
    vector<ShrinkableBase>& elements = base.getMutableRef();
    for (int value : values) {
        elements.push_back(ShrinkableBase(shrinkIntegral<int>(value)));
    }
    return shrinkListLike<vector, int>(base, minSize, false, true);
}

template <typename StringLike>
struct StringLikeShrinkInput
{
    StringLike value;
    vector<int> bytePositions;
};

template <typename StringLike>
StringLikeShrinkInput<StringLike> makeAsciiStringLikeInput(size_t charsize)
{
    StringLikeShrinkInput<StringLike> input;
    input.bytePositions.reserve(charsize + 1);

    if constexpr (is_same_v<StringLike, UTF16BEString> || is_same_v<StringLike, UTF16LEString>) {
        vector<uint8_t> bytes;
        bytes.reserve(charsize * 2);
        for (size_t index = 0; index < charsize; ++index) {
            input.bytePositions.push_back(static_cast<int>(bytes.size()));
            if constexpr (is_same_v<StringLike, UTF16BEString>) {
                util::encodeUTF16BE('x', bytes);
            } else {
                util::encodeUTF16LE('x', bytes);
            }
        }
        input.bytePositions.push_back(static_cast<int>(bytes.size()));
        input.value = StringLike(bytes.size(), ' ');
        for (size_t index = 0; index < bytes.size(); ++index) {
            input.value[index] = static_cast<char>(bytes[index]);
        }
    } else {
        input.value = StringLike(charsize, 'x');
        for (size_t index = 0; index <= charsize; ++index) {
            input.bytePositions.push_back(static_cast<int>(index));
        }
    }

    return input;
}

template <typename T, typename SizeOf>
bool shrinkTreeRespectsSizeBounds(const Shrinkable<T>& root, size_t minSize, SizeOf sizeOf)
{
    const auto values = collectPreorderValues(root);
    const size_t rootSize = sizeOf(root.getRef());
    return all_of(values.begin(), values.end(), [minSize, rootSize, sizeOf](const T& value) {
        const size_t size = sizeOf(value);
        return minSize <= size && size <= rootSize;
    });
}

bool stringFamiliesRespectMinimumSize(size_t minSize, size_t excess)
{
    const size_t charsize = minSize + excess;
    const auto plain = shrinkString(string(charsize, 'x'), minSize);
    const auto size = [](const auto& value) { return value.size(); };

    const auto respectsStringLikeMinimum = [minSize, charsize]<typename StringLike>() {
        const auto input = makeAsciiStringLikeInput<StringLike>(charsize);
        const auto root = shrinkStringLike<StringLike>(input.value, minSize, charsize, input.bytePositions);
        return shrinkTreeRespectsSizeBounds(root, minSize, [](const StringLike& value) {
            return value.charsize();
        });
    };

    return shrinkTreeRespectsSizeBounds(plain, minSize, size) &&
           respectsStringLikeMinimum.template operator()<UTF8String>() &&
           respectsStringLikeMinimum.template operator()<CESU8String>() &&
           respectsStringLikeMinimum.template operator()<UTF16BEString>() &&
           respectsStringLikeMinimum.template operator()<UTF16LEString>();
}

}  // namespace

TEST(ShrinkTreeContracts, integral_shrinks_preserve_root_and_move_toward_zero)
{
    matrix([](int root) {
        const auto values = collectPreorderValues(shrinkIntegral<int>(root));

        ASSERT_FALSE(values.empty());
        EXPECT_EQ(values.front(), root);

        for (int value : values) {
            EXPECT_LE(util::abs(value), util::abs(root));
            if (root > 0) {
                EXPECT_GE(value, 0);
            } else if (root < 0) {
                EXPECT_LE(value, 0);
            } else {
                EXPECT_EQ(value, 0);
            }
        }
    }, {-20, -8, -1, 0, 1, 8, 20});
}

TEST(ShrinkTreeContracts, filter_removes_rejected_nodes_at_every_traversed_depth)
{
    const auto shrinkable = util::binarySearchShrinkable(20).filter([](const int64_t& value) {
        return value > 10;
    });

    const auto values = collectPreorderValues(shrinkable);

    ASSERT_FALSE(values.empty());
    EXPECT_EQ(values.front(), 20);
    for (int64_t value : values) {
        EXPECT_GT(value, 10);
    }
}

TEST(ShrinkTreeContracts, map_transforms_values_without_changing_traversal_shape)
{
    const auto originalValues = collectPreorderValues(shrinkIntegral<int>(8));
    const auto mappedValues = collectPreorderValues(shrinkIntegral<int>(8).map<int>([](const int& value) {
        return value + 10;
    }));

    ASSERT_EQ(originalValues.size(), mappedValues.size());
    for (size_t index = 0; index < originalValues.size(); ++index) {
        EXPECT_EQ(mappedValues[index], originalValues[index] + 10);
    }
}

TEST(ShrinkTreeContracts, list_membership_shrinks_respect_minimum_size_and_remain_unique)
{
    const vector<int> root{1, 2, 3, 4, 5};
    const size_t minSize = 2;
    const auto values = collectPreorderValues(makeIntegerVectorShrinkable(root, minSize));
    set<vector<int>> uniqueValues(values.begin(), values.end());

    ASSERT_FALSE(values.empty());
    EXPECT_EQ(values.front(), root);
    EXPECT_EQ(uniqueValues.size(), values.size());
    for (const auto& value : values) {
        EXPECT_GE(value.size(), minSize);
        EXPECT_LE(value.size(), root.size());
    }
}

TEST(ShrinkTreeContracts, map_key_shrinks_preserve_minimum_size_after_collisions)
{
    const auto contract = [](size_t minSize) {
        auto pairs = make_shrinkable<vector<ShrinkableBase>>();
        auto& values = pairs.getMutableRef();
        values.push_back(ShrinkableBase(shrinkPair(Shrinkable<int>(1), Shrinkable<int>(10))));
        for (size_t key = 2; key <= minSize; ++key) {
            values.push_back(ShrinkableBase(shrinkPair(
                shrinkIntegral<int>(static_cast<int>(key)), Shrinkable<int>(static_cast<int>(key * 10)))));
        }

        const auto root = shrinkMap<int, int>(pairs, minSize);
        PROP_ASSERT(shrinkTreeRespectsSizeBounds(root, minSize, [](const map<int, int>& value) {
            return value.size();
        }));
        return true;
    };

    EXPECT_TRUE(property(contract)
                    .matrix({size_t{2}, size_t{3}, size_t{4}})
                    .setNumRuns(kShrinkContractRuns)
                    .forAll(gen::interval<size_t>(2, 5)));
}

TEST(ShrinkTreeContracts, strings_and_stringlikes_preserve_minimum_size_across_the_full_tree)
{
    const auto contract = [](size_t minSize, size_t excess) {
        PROP_ASSERT(stringFamiliesRespectMinimumSize(minSize, excess));
        return true;
    };

    EXPECT_TRUE(property(contract)
                    .matrix({size_t{0}, size_t{1}, size_t{2}, size_t{3}, size_t{8}},
                            {size_t{0}, size_t{1}, size_t{2}, size_t{5}})
                    .setNumRuns(kContractRuns)
                    .forAll(gen::interval<size_t>(0, 16), gen::interval<size_t>(0, 16)));
}

TEST(ShrinkTreeContracts, concat_and_andthen_place_fallback_candidates_at_distinct_depths)
{
    using Shr = Shrinkable<int>;
    using Elem = Shr::StreamElementType;
    using Stream = Shr::StreamType;

    const auto fallback = Stream::one<Elem>(Shrinkable<int>(3));
    const auto concatValues = collectDirectChildren(shrinkIntegral<int>(2).concatStatic(fallback));
    const auto andThenValues = collectDirectChildren(shrinkIntegral<int>(2).andThenStatic(fallback));
    const auto andThenFullValues = collectPreorderValues(shrinkIntegral<int>(2).andThenStatic(fallback));

    EXPECT_EQ(concatValues, vector<int>({0, 1, 3}));
    EXPECT_EQ(andThenValues, vector<int>({0, 1}));
    EXPECT_NE(util::find(andThenFullValues.begin(), andThenFullValues.end(), 3), andThenFullValues.end());
}
