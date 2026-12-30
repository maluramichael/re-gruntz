// A list that shows one page of rows at a time. With more entries than rows the last row is a button that turns the
// page, and after the last page it starts over.
#pragma once

#include <algorithm>
#include <cstddef>

namespace gruntz {

struct ListPager {
    size_t first = 0;  // first entry shown
    size_t shown = 0;  // rows with an entry

    // Sets the page for a list of total entries and returns the end of it.
    size_t show(size_t total, size_t rows) {
        if (first >= total) first = 0;
        const size_t end = (std::min)(total, first + (total > rows ? rows - 1 : rows));
        shown = end - first;
        return end;
    }
    void next() { first += shown; }
};

}  // namespace gruntz
