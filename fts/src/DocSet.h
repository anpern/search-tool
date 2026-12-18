// DocSet.h — множество документов как отсортированный вектор идентификаторов.
// Операции пересечения, объединения и разности выполняются слиянием
// двух отсортированных последовательностей за O(n + m).
#pragma once

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

namespace fts {

using DocId = std::uint32_t;
using DocSet = std::vector<DocId>;

inline DocSet intersect(const DocSet& a, const DocSet& b) {
    DocSet result;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(result));
    return result;
}

inline DocSet unite(const DocSet& a, const DocSet& b) {
    DocSet result;
    std::set_union(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(result));
    return result;
}

inline DocSet subtract(const DocSet& a, const DocSet& b) {
    DocSet result;
    std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(result));
    return result;
}

}  // namespace fts
