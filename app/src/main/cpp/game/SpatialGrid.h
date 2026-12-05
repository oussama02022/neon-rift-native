// Hashed uniform grid for "first overlapping circle" queries (A6). It returns exactly what a linear scan in
// index order would return, so using it never changes simulation results. Storage is reused between builds.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace neon {

class SpatialGrid {
public:
    // items need .x .y .r; radiusScale converts r to world units. cell: cell size in world units.
    template <class T>
    void build(const std::vector<T>& items, float cell, float radiusScale) {
        inv_ = 1.0f / cell;
        maxR_ = 0;
        count_ = (int)items.size();
        std::fill(head_, head_ + kBuckets, -1);
        next_.resize(items.size());
        for (int i = count_ - 1; i >= 0; i--) {
            const int h = bucket(coord(items[i].x), coord(items[i].y));
            next_[i] = head_[h];
            head_[h] = i;
            maxR_ = std::max(maxR_, items[i].r * radiusScale);
        }
    }

    // Lowest index accepted by pred among items whose circle may reach a circle of radius r at (x, y); -1 if none.
    // pred must be false for items that do not overlap that circle.
    template <class Pred>
    int first(float x, float y, float r, Pred pred) const {
        const float reach = r + maxR_;
        const int x0 = coord(x - reach), x1 = coord(x + reach), y0 = coord(y - reach), y1 = coord(y + reach);
        if ((long long)(x1 - x0 + 1) * (y1 - y0 + 1) >= count_) {  // wider than the population: scan directly
            for (int i = 0; i < count_; i++) if (pred(i)) return i;
            return -1;
        }
        int best = count_;
        for (int cx = x0; cx <= x1; cx++)
            for (int cy = y0; cy <= y1; cy++)
                for (int i = head_[bucket(cx, cy)]; i >= 0 && i < best; i = next_[i])  // chains are in index order
                    if (pred(i)) { best = i; break; }
        return best < count_ ? best : -1;
    }

private:
    static constexpr int kBuckets = 256;
    int coord(float v) const {
        const float c = std::floor(v * inv_);
        return c > -1e6f && c < 1e6f ? (int)c : 0;
    }
    static int bucket(int x, int y) { return (int)(((unsigned)x * 73856093u ^ (unsigned)y * 19349663u) % kBuckets); }

    int head_[kBuckets] = {};
    std::vector<int> next_;
    float inv_ = 1, maxR_ = 0;
    int count_ = 0;
};

}  // namespace neon
