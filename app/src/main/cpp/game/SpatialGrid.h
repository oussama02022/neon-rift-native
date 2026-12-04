// Uniform spatial grid for circle-vs-circle broad phase (A6). Replaces O(n*m) scans (bullets x enemies) with
// near-neighbour queries. Header-only, no allocation after warm-up (buffers are reused every frame), deterministic:
// candidates come back ordered by cell then insertion id, never by hash order.
//
// Usage per frame:   grid.clear(); for each enemy: grid.insert(i, x, y, r);  grid.build();
//                    grid.query(bx, by, br, [&](int id) { exact circle test here; });
// `ids` are caller-chosen non-negative integers (typically indices into a vector). Candidates are a SUPERSET of the
// true overlaps (every circle whose bounding cells touch the query's cells); always finish with the exact test.
//
// NOT wired into Game yet (no behaviour change): wiring it into updateBullets changes the order in which a bullet
// meets overlapping enemies, so it must be done together with running `bash tests/run.sh` (see CONVERSION_PLAN A6).
// Measured on the host (tests/spatial_grid_test.cpp): 1400 bullets x 120 enemies, 200 frames: brute force 115 ms, grid 19 ms (-O2).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace neon {

class SpatialGrid {
public:
    explicit SpatialGrid(float cellSize = .25f) : inv_(1.0f / cellSize) {}

    void setCellSize(float cellSize) { inv_ = 1.0f / cellSize; }

    void clear() { items_.clear(); cells_.clear(); built_ = false; }

    void insert(int id, float x, float y, float r) { items_.push_back({id, x, y, r}); built_ = false; }

    // Sorts the (cell, id) pairs once; call after the last insert of the frame.
    void build() {
        cells_.clear();
        int maxId = -1;
        for (const Item& it : items_) {
            maxId = std::max(maxId, it.id);
            const int x0 = cell(it.x - it.r), x1 = cell(it.x + it.r), y0 = cell(it.y - it.r), y1 = cell(it.y + it.r);
            for (int cy = y0; cy <= y1; cy++)
                for (int cx = x0; cx <= x1; cx++) cells_.push_back({key(cx, cy), it.id});
        }
        std::sort(cells_.begin(), cells_.end(), [](const Entry& a, const Entry& b) { return a.key != b.key ? a.key < b.key : a.id < b.id; });
        if ((int)stamp_.size() <= maxId) stamp_.resize(maxId + 1, 0);
        built_ = true;
    }

    // Calls fn(id) once per candidate whose cells touch the query circle's cells.
    template <class F>
    void query(float x, float y, float r, F&& fn) const {
        if (!built_) return;
        if (++cur_ == 0) { std::fill(stamp_.begin(), stamp_.end(), 0u); cur_ = 1; }  // wrap-around guard
        const int x0 = cell(x - r), x1 = cell(x + r), y0 = cell(y - r), y1 = cell(y + r);
        for (int cy = y0; cy <= y1; cy++)
            for (int cx = x0; cx <= x1; cx++) {
                const std::int64_t k = key(cx, cy);
                auto lo = std::lower_bound(cells_.begin(), cells_.end(), k, [](const Entry& e, std::int64_t v) { return e.key < v; });
                for (; lo != cells_.end() && lo->key == k; ++lo) {
                    if (stamp_[lo->id] == cur_) continue;  // already reported (circle spans several cells)
                    stamp_[lo->id] = cur_;
                    fn(lo->id);
                }
            }
    }

    int size() const { return (int)items_.size(); }

private:
    struct Item { int id; float x, y, r; };
    struct Entry { std::int64_t key; int id; };

    int cell(float v) const { return (int)std::floor(v * inv_); }
    static std::int64_t key(int cx, int cy) {  // unsigned arithmetic: shifting negative values is undefined behaviour
        return (std::int64_t)(((std::uint64_t)(std::uint32_t)cx << 32) | (std::uint64_t)(std::uint32_t)cy);
    }

    float inv_;
    std::vector<Item> items_;
    std::vector<Entry> cells_;
    mutable std::vector<std::uint32_t> stamp_;
    mutable std::uint32_t cur_ = 0;
    bool built_ = false;
};

}  // namespace neon
