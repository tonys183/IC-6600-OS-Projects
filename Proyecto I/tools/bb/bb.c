#include "bb.h"
#include "tools/pair/pair.h"
#define ll long long

ll search(const pair_ll *points, ll n, ll k) {
    ll low = 0, high = n-1;
    while (low <= high) {
        ll mid = low + ((high - low) >> 1);
        if (points[mid].second == k) return mid;
        if (points[mid].second < k) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

size_t search_ll(const ll *points, size_t n, ll k) {
    size_t low = 0, high = n;
    while (low < high) {
        size_t mid = low + ((high-low) >> 1);
        if (points[mid] < k) low = mid+1;
        else high = mid;
    }
    return low < n && points[low] == k ? low : n;
}
