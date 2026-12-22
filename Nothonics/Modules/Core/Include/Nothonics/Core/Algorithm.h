#pragma once

#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/TypeTraits.h>

// Sorting and searching over contiguous ranges.
namespace nt {

template <typename T>
struct Less {
    constexpr bool operator()(const T& a, const T& b) const { return a < b; }
};

template <typename T>
struct Greater {
    constexpr bool operator()(const T& a, const T& b) const { return b < a; }
};

namespace detail {

template <typename T, typename Compare>
void insertionSort(T* items, isize count, Compare& less) {
    for (isize i = 1; i < count; ++i) {
        T value = nt::move(items[i]);
        isize j = i - 1;
        while (j >= 0 && less(value, items[j])) {
            items[j + 1] = nt::move(items[j]);
            --j;
        }
        items[j + 1] = nt::move(value);
    }
}

template <typename T, typename Compare>
void siftDown(T* items, isize root, isize count, Compare& less) {
    while (2 * root + 1 < count) {
        isize child = 2 * root + 1;
        if (child + 1 < count && less(items[child], items[child + 1])) {
            ++child;
        }
        if (!less(items[root], items[child])) {
            return;
        }
        nt::swap(items[root], items[child]);
        root = child;
    }
}

template <typename T, typename Compare>
void heapSort(T* items, isize count, Compare& less) {
    for (isize start = count / 2 - 1; start >= 0; --start) {
        siftDown(items, start, count, less);
    }
    for (isize end = count - 1; end > 0; --end) {
        nt::swap(items[0], items[end]);
        siftDown(items, 0, end, less);
    }
}

// Introsort: quicksort with median-of-three pivots, falling back to heapsort when recursion gets
// too deep and to insertion sort for small ranges. O(n log n) worst case.
template <typename T, typename Compare>
void introSort(T* items, isize count, int depthLimit, Compare& less) {
    while (count > 16) {
        if (depthLimit == 0) {
            heapSort(items, count, less);
            return;
        }
        --depthLimit;

        // Order first, middle and last; the middle becomes the pivot, parked at count - 2.
        const isize middle = count / 2;
        if (less(items[middle], items[0])) {
            nt::swap(items[middle], items[0]);
        }
        if (less(items[count - 1], items[0])) {
            nt::swap(items[count - 1], items[0]);
        }
        if (less(items[count - 1], items[middle])) {
            nt::swap(items[count - 1], items[middle]);
        }
        nt::swap(items[middle], items[count - 2]);
        const T& pivot = items[count - 2];

        // items[0] <= pivot <= items[count - 1] act as sentinels for the scans.
        isize i = 0;
        isize j = count - 2;
        for (;;) {
            while (less(items[++i], pivot)) {
            }
            while (less(pivot, items[--j])) {
            }
            if (i >= j) {
                break;
            }
            nt::swap(items[i], items[j]);
        }
        nt::swap(items[i], items[count - 2]);

        // Recurse into the smaller side; loop on the larger one.
        const isize leftCount = i;
        const isize rightCount = count - i - 1;
        if (leftCount < rightCount) {
            introSort(items, leftCount, depthLimit, less);
            items += i + 1;
            count = rightCount;
        } else {
            introSort(items + i + 1, rightCount, depthLimit, less);
            count = leftCount;
        }
    }
    insertionSort(items, count, less);
}

} // namespace detail

// Sorts in place (not stable). `less(a, b)` must be a strict weak ordering.
template <typename T, typename Compare = Less<T>>
void sort(Span<T> items, Compare less = {}) {
    const isize count = static_cast<isize>(items.size());
    if (count < 2) {
        return;
    }
    int depthLimit = 0;
    for (isize n = count; n > 1; n >>= 1) {
        depthLimit += 2;
    }
    detail::introSort(items.data(), count, depthLimit, less);
}

// Stable insertion sort; best for small or nearly sorted ranges.
template <typename T, typename Compare = Less<T>>
void insertionSort(Span<T> items, Compare less = {}) {
    detail::insertionSort(items.data(), static_cast<isize>(items.size()), less);
}

template <typename T, typename Compare = Less<T>>
bool isSorted(Span<const T> items, Compare less = {}) {
    for (usize i = 1; i < items.size(); ++i) {
        if (less(items[i], items[i - 1])) {
            return false;
        }
    }
    return true;
}

// Index of the first element not less than `value` (items must be sorted).
template <typename T, typename V, typename Compare = Less<T>>
usize lowerBound(Span<const T> items, const V& value, Compare less = {}) {
    usize first = 0;
    usize count = items.size();
    while (count > 0) {
        const usize half = count / 2;
        if (less(items[first + half], value)) {
            first += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

// Index of the first element greater than `value` (items must be sorted).
template <typename T, typename V, typename Compare = Less<T>>
usize upperBound(Span<const T> items, const V& value, Compare less = {}) {
    usize first = 0;
    usize count = items.size();
    while (count > 0) {
        const usize half = count / 2;
        if (!less(value, items[first + half])) {
            first += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

inline constexpr usize kNotFound = kMaxUSize;

// Index of an element equal to `value` in sorted items, or kNotFound.
template <typename T, typename V, typename Compare = Less<T>>
usize binarySearch(Span<const T> items, const V& value, Compare less = {}) {
    const usize index = lowerBound(items, value, less);
    return (index < items.size() && !less(value, items[index])) ? index : kNotFound;
}

// Index of the first element equal to `value`, or kNotFound.
template <typename T, typename V>
usize find(Span<const T> items, const V& value) {
    for (usize i = 0; i < items.size(); ++i) {
        if (items[i] == value) {
            return i;
        }
    }
    return kNotFound;
}

// Index of the first element satisfying `predicate`, or kNotFound.
template <typename T, typename Predicate>
usize findIf(Span<const T> items, Predicate predicate) {
    for (usize i = 0; i < items.size(); ++i) {
        if (predicate(items[i])) {
            return i;
        }
    }
    return kNotFound;
}

template <typename T>
void reverse(Span<T> items) {
    for (usize i = 0, j = items.size(); i + 1 < j; ++i, --j) {
        nt::swap(items[i], items[j - 1]);
    }
}

} // namespace nt
