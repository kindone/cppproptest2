#pragma once
#include "proptest/Shrinkable.hpp"
#include "proptest/shrinker/integral.hpp"

namespace proptest {

template <typename StringLike>
Shrinkable<StringLike> shrinkStringLike(const StringLike& str, size_t minSize, size_t charsize, const vector<int>& bytePositions) {
    auto shrinkRear =
        shrinkIntegral<uint64_t>(charsize - minSize)
            .template map<StringLike>([str, minSize, bytePositions](const uint64_t& _size) -> StringLike {
                if (bytePositions.empty())
                    return StringLike();
                else
                    return StringLike(str.substr(0, bytePositions[_size + minSize]));
            });

    return shrinkRear.concat([minSize, bytePositions](const Shrinkable<StringLike>& shr) {
        const auto& str = shr.getRef();
        size_t maxSizeCopy = str.charsize();
        if (maxSizeCopy <= minSize)
            return Shrinkable<StringLike>::StreamType::empty();

        // Explore smaller complete-character removals while preserving minSize.
        // The rear-shrink path already covers minimum-length candidates.
        const size_t maxDrop = maxSizeCopy - minSize;
        auto frontRemoval =
            shrinkIntegral<uint64_t>(maxDrop - 1)
                .map<StringLike>([str, maxSizeCopy, bytePositions](const uint64_t& offset) {
                    const size_t drop = 1 + offset;
                    return StringLike(str.substr(bytePositions[drop],
                                                  bytePositions[maxSizeCopy] - bytePositions[drop]));
                });
        return frontRemoval.getShrinks();
    });
}

}
