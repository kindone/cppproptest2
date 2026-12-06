#include "proptest/shrinker/string.hpp"
#include "proptest/shrinker/integral.hpp"

namespace proptest {

Shrinkable<string> shrinkString(const string& str, size_t minSize) {
    size_t size = str.size();

    // "abc" -> ["", "a", "ab"]
    auto shrinkRear =
        shrinkIntegral<uint64_t>(size - minSize).map<string>([str, minSize](const uint64_t& theSize) {
            return str.substr(0, theSize + minSize);
        });

    // shrink front
    return shrinkRear.concat([minSize](const Shrinkable<string>& shr) {
        const auto& str = shr.getRef();
        size_t maxSizeCopy = str.size();
        if (str.size() <= minSize)
            return Shrinkable<string>::StreamType::empty();

        // Explore smaller valid front removals. The rear-shrink path already
        // covers minimum-length candidates, so use only this shrinkable's children.
        const size_t maxDrop = maxSizeCopy - minSize;
        auto frontRemoval = shrinkIntegral<uint64_t>(maxDrop - 1)
                                .map<string>([str, maxSizeCopy](const uint64_t& offset) {
                                    const size_t drop = 1 + offset;
                                    return str.substr(drop, maxSizeCopy - drop);
                                });
        return frontRemoval.getShrinks();
    });
}

} // namespace proptest
