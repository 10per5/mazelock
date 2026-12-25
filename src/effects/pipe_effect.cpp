#include "pipe_effect.hpp"
#include "pixel_art.hpp"
#include "ui/game_keys.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

static std::mt19937 rng{std::random_device{}()};

static int rand_int(int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng);
}

static constexpr uint32_t UNDRAW_COLOR = 0xFFFFAA00;

PipeEffect::Dir PipeEffect::opposite(Dir d) {
    return static_cast<Dir>((static_cast<int>(d) + 2) % 4);
}

int PipeEffect::grid_x(Dir d) {
    return (d == Dir::E) ? 1 : (d == Dir::W) ? -1 : 0;
}

int PipeEffect::grid_y(Dir d) {
    return (d == Dir::S) ? 1 : (d == Dir::N) ? -1 : 0;
}

int PipeEffect::cell_x0(int gx) const { return gx * cache_w_ / grid_w_; }
int PipeEffect::cell_x1(int gx) const { return (gx + 1) * cache_w_ / grid_w_; }
int PipeEffect::cell_y0(int gy) const { return gy * cache_h_ / grid_h_; }
int PipeEffect::cell_y1(int gy) const { return (gy + 1) * cache_h_ / grid_h_; }

PipeEffect::PipeEffect() {
    current_color_ = PALETTE[rand_int(0, 7)];
    tip_gx_ = 0;
    tip_gy_ = 0;
    tip_dir_ = static_cast<Dir>(rand_int(0, 3));
}

bool PipeEffect::handles_key(KeySymbol ks) const {
    return gamekeys::is_movement_key(ks);
}

void PipeEffect::on_key(KeySymbol ks, bool press) {
    if (!press || phase_ != DRAW) return;
    Dir d = Dir::E;
    if (gamekeys::is_up(ks)) d = Dir::N;
    else if (gamekeys::is_down(ks)) d = Dir::S;
    else if (gamekeys::is_left(ks)) d = Dir::W;
    else if (gamekeys::is_right(ks)) d = Dir::E;
    else return;
    steering_ = true;
    steer_dir_ = d;
}

bool PipeEffect::respawn_tip() {
    for (int attempt = 0; attempt < 200; ++attempt) {
        int gx = rand_int(1, std::max(1, grid_w_ - 2));
        int gy = rand_int(1, std::max(1, grid_h_ - 2));
        Dir d = static_cast<Dir>(rand_int(0, 3));
        int nx = gx + grid_x(d);
        int ny = gy + grid_y(d);
        if (nx < 0 || nx >= grid_w_ || ny < 0 || ny >= grid_h_) continue;
        if (occupied(nx, ny, d) || occupied(nx, ny, opposite(d))) continue;
        int idx = gy * grid_w_ + gx;
        if (occ_[idx] != 0) continue;
        current_color_ = PALETTE[rand_int(0, 7)];
        occ_[idx] |= static_cast<uint8_t>(bit(d));
        cell_color_[idx] = current_color_;
        segments_.push_back({gx, gy, d, current_color_});
        redraw_cell(gx, gy);
        tip_gx_ = gx;
        tip_gy_ = gy;
        tip_dir_ = d;
        return true;
    }
    return false;
}

void PipeEffect::build_background() {
    bg_.resize(static_cast<size_t>(cache_w_) * cache_h_);
    for (int y = 0; y < cache_h_; ++y) {
        float fy = static_cast<float>(y) / static_cast<float>(cache_h_ - 1);
        for (int x = 0; x < cache_w_; ++x) {
            float fx = static_cast<float>(x) / static_cast<float>(cache_w_ - 1);
            float dx = (fx - 0.5f) * 2.0f;
            float dy = (fy - 0.5f) * 2.0f;
            float vig = 1.0f - 0.28f * std::clamp(dx * dx + dy * dy, 0.0f, 1.0f);
            float n = (px::hash2(x, y) - 0.5f) * 7.0f;
            int r = static_cast<int>((12.0f + 8.0f * fy + 4.0f * fx + n) * vig);
            int g = static_cast<int>((17.0f + 12.0f * fy + 5.0f * fx + n) * vig);
            int b = static_cast<int>((26.0f + 18.0f * fy + 7.0f * fx + n) * vig);
            bg_[static_cast<size_t>(y) * cache_w_ + x] = px::rgb(r, g, b);
        }
    }
}

void PipeEffect::seed_chain() {
    std::fill(occ_.begin(), occ_.end(), 0);
    std::fill(cell_color_.begin(), cell_color_.end(), 0);
    std::fill(undraw_mask_.begin(), undraw_mask_.end(), 0);
    segments_.clear();
    undraw_segments_.clear();

    tip_gx_ = grid_w_ / 2;
    tip_gy_ = grid_h_ / 2;
    tip_dir_ = static_cast<Dir>(rand_int(0, 3));

    Dir d = tip_dir_;
    int gx = tip_gx_, gy = tip_gy_;
    int chain_len = rand_int(3, 6);

    occ_[gy * grid_w_ + gx] |= bit(d);
    cell_color_[gy * grid_w_ + gx] = current_color_;
    segments_.push_back({gx, gy, d, current_color_});

    for (int i = 0; i < chain_len; ++i) {
        int nx = gx + grid_x(d);
        int ny = gy + grid_y(d);
        if (nx < 0 || nx >= grid_w_ || ny < 0 || ny >= grid_h_) break;

        occ_[ny * grid_w_ + nx] |= bit(opposite(d)) | bit(d);
        cell_color_[ny * grid_w_ + nx] = current_color_;
        segments_.push_back({nx, ny, d, current_color_});

        gx = nx;
        gy = ny;
    }

    tip_gx_ = gx;
    tip_gy_ = gy;
    tip_dir_ = d;
}

void PipeEffect::resize(int width, int height) {
    cache_w_ = std::max(1, width);
    cache_h_ = std::max(1, height);
    cache_.assign(static_cast<size_t>(cache_w_) * cache_h_, 0xFF111822);
    build_background();

    // Keep the original 24x18-ish grid density while letting cells cover the
    // full cache (no dead margin on the right/bottom).
    grid_w_ = std::max(4, cache_w_ / 13);
    grid_h_ = std::max(4, cache_h_ / 11);
    occ_.assign(static_cast<size_t>(grid_w_) * grid_h_, 0);
    cell_color_.assign(static_cast<size_t>(grid_w_) * grid_h_, 0);
    undraw_mask_.assign(static_cast<size_t>(grid_w_) * grid_h_, 0);
    erased_.assign(static_cast<size_t>(grid_w_) * grid_h_, 0);
    segments_.clear();
    undraw_segments_.clear();
    phase_ = DRAW;
    erased_count_ = 0;
    idle_timer_ = 0.0f;
    dirty_ = true;
    lut_w_ = -1;

    seed_chain();
}

void PipeEffect::redraw_cell(int gx, int gy) {
    if (gx < 0 || gx >= grid_w_ || gy < 0 || gy >= grid_h_) return;
    int x0 = cell_x0(gx);
    int x1 = cell_x1(gx);
    int y0 = cell_y0(gy);
    int y1 = cell_y1(gy);
    int w = x1 - x0;
    if (w <= 0 || y1 <= y0) return;

    for (int y = y0; y < y1; ++y) {
        std::memcpy(&cache_[static_cast<size_t>(y) * cache_w_ + x0],
                    &bg_[static_cast<size_t>(y) * cache_w_ + x0],
                    static_cast<size_t>(w) * sizeof(uint32_t));
    }

    int idx = gy * grid_w_ + gx;
    if (occ_[idx])
        draw_pipe_cell(cache_.data(), cache_w_, cache_h_, gx, gy, occ_[idx],
                       cell_color_[idx]);
    if (undraw_mask_[idx])
        draw_pipe_cell(cache_.data(), cache_w_, cache_h_, gx, gy,
                       undraw_mask_[idx], UNDRAW_COLOR, 0.55f);
}

bool PipeEffect::occupied(int gx, int gy, Dir d) const {
    if (gx < 0 || gx >= grid_w_ || gy < 0 || gy >= grid_h_)
        return true;
    return (occ_[gy * grid_w_ + gx] & bit(d)) != 0;
}

int PipeEffect::longest_run(int gx, int gy, Dir d) const {
    int count = 0;
    int x = gx, y = gy;
    while (true) {
        x += grid_x(d);
        y += grid_y(d);
        if (x < 0 || x >= grid_w_ || y < 0 || y >= grid_h_)
            break;
        if (erased_[y * grid_w_ + x])
            break;
        ++count;
    }
    return count;
}

PipeEffect::Dir PipeEffect::best_dir(int gx, int gy) const {
    Dir best = Dir::N;
    int best_len = -1;
    for (int i = 0; i < 4; ++i) {
        Dir d = static_cast<Dir>(i);
        int len = longest_run(gx, gy, d);
        if (len > best_len) {
            best_len = len;
            best = d;
        }
    }
    return best;
}

void PipeEffect::clear_undraw_trail() {
    for (const auto& seg : undraw_segments_) {
        int idx = seg.gy * grid_w_ + seg.gx;
        if (idx >= 0 && idx < static_cast<int>(undraw_mask_.size()))
            undraw_mask_[idx] = 0;
        redraw_cell(seg.gx, seg.gy);
    }
    undraw_segments_.clear();
}

void PipeEffect::grow() {
    if (phase_ == UNDRAW) {
        int total = grid_w_ * grid_h_;
        if (erased_count_ >= total) {
            phase_ = IDLE;
            idle_timer_ = 5.0f;
            std::fill(occ_.begin(), occ_.end(), 0);
            std::fill(cell_color_.begin(), cell_color_.end(), 0);
            std::fill(undraw_mask_.begin(), undraw_mask_.end(), 0);
            std::fill(erased_.begin(), erased_.end(), 0);
            erased_count_ = 0;
            segments_.clear();
            undraw_segments_.clear();
            dirty_ = true;
            return;
        }

        // No active undraw pipe — start one at a random non-erased cell
        if (undraw_segments_.empty()) {
            int start = rand_int(0, total - 1);
            int ci = -1;
            for (int i = 0; i < total; ++i) {
                int idx = (start + i) % total;
                if (!erased_[idx]) {
                    ci = idx;
                    break;
                }
            }
            if (ci < 0) return;

            int gx = ci % grid_w_;
            int gy = ci / grid_w_;
            Dir d = best_dir(gx, gy);

            // Clear existing draw data at this cell
            for (auto it = segments_.begin(); it != segments_.end();) {
                if (it->gx == gx && it->gy == gy)
                    it = segments_.erase(it);
                else
                    ++it;
            }
            occ_[ci] = 0;
            cell_color_[ci] = 0;
            erased_[ci] = 1;
            ++erased_count_;

            undraw_gx_ = gx;
            undraw_gy_ = gy;
            undraw_dir_ = d;
            undraw_mask_[ci] = static_cast<uint8_t>(bit(d));
            undraw_segments_.push_back({gx, gy, d, UNDRAW_COLOR});
            redraw_cell(gx, gy);
            return;
        }

        // Choose the best direction from the current tip
        Dir d = best_dir(undraw_gx_, undraw_gy_);
        int nx = undraw_gx_ + grid_x(d);
        int ny = undraw_gy_ + grid_y(d);

        // Stop if we hit the edge or an already-erased cell
        if (nx < 0 || nx >= grid_w_ || ny < 0 || ny >= grid_h_ ||
            erased_[ny * grid_w_ + nx]) {
            clear_undraw_trail();
            return;
        }

        bool new_trail = false;
        if (d != undraw_dir_) {
            clear_undraw_trail();
            new_trail = true;
        }

        // Remove old draw data at the new cell, mark erased
        for (auto it = segments_.begin(); it != segments_.end();) {
            if (it->gx == nx && it->gy == ny)
                it = segments_.erase(it);
            else
                ++it;
        }
        int nidx = ny * grid_w_ + nx;
        occ_[nidx] = 0;
        cell_color_[nidx] = 0;
        erased_[nidx] = 1;
        ++erased_count_;

        undraw_gx_ = nx;
        undraw_gy_ = ny;
        undraw_dir_ = d;
        undraw_mask_[nidx] = static_cast<uint8_t>(
            new_trail ? bit(d) : (bit(d) | bit(opposite(d))));
        undraw_segments_.push_back({nx, ny, d, UNDRAW_COLOR});
        redraw_cell(nx, ny);
        return;
    }

    if (phase_ == IDLE)
        return;

    // === DRAW phase ===
    Dir move_dir = steering_ ? steer_dir_ : tip_dir_;
    int nx = tip_gx_ + grid_x(move_dir);
    int ny = tip_gy_ + grid_y(move_dir);

    bool can_move = nx >= 0 && nx < grid_w_ && ny >= 0 && ny < grid_h_ &&
                    !occupied(nx, ny, move_dir) &&
                    !occupied(nx, ny, opposite(move_dir));

    if (can_move) {
        // Connect the source cell too — this is what makes corners join up
        // instead of leaving a gap between two half-tubes.
        int sidx = tip_gy_ * grid_w_ + tip_gx_;
        occ_[sidx] |= static_cast<uint8_t>(bit(move_dir));

        int nidx = ny * grid_w_ + nx;
        occ_[nidx] |= static_cast<uint8_t>(bit(move_dir) |
                                           bit(opposite(move_dir)));
        cell_color_[nidx] = current_color_;
        segments_.push_back({nx, ny, move_dir, current_color_});

        redraw_cell(tip_gx_, tip_gy_);
        redraw_cell(nx, ny);
        tip_gx_ = nx;
        tip_gy_ = ny;
        tip_dir_ = move_dir;
        return;
    }

    if (steering_) {
        // Player crashed into a wall/occupied cell: restart the snake at
        // another free spot and hand control back to the automatic growth
        // until the arrows are used again.
        steering_ = false;
        if (respawn_tip()) return;
        phase_ = UNDRAW;
        erased_count_ = 0;
        std::fill(erased_.begin(), erased_.end(), 0);
        std::fill(undraw_mask_.begin(), undraw_mask_.end(), 0);
        undraw_segments_.clear();
        return;
    }

    Dir candidates[4];
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        Dir d = static_cast<Dir>(i);
        int cx = tip_gx_ + grid_x(d);
        int cy = tip_gy_ + grid_y(d);
        if (!occupied(cx, cy, d) && !occupied(cx, cy, opposite(d)))
            candidates[n++] = d;
    }

    if (n > 0) {
        tip_dir_ = candidates[rand_int(0, n - 1)];
        grow();
        return;
    }

    for (int attempt = 0; attempt < 100; ++attempt) {
        int gx = rand_int(1, std::max(1, grid_w_ - 2));
        int gy = rand_int(1, std::max(1, grid_h_ - 2));
        Dir d = static_cast<Dir>(rand_int(0, 3));
        if (!occupied(gx, gy, d) && !occupied(gx, gy, opposite(d)) &&
            occ_[gy * grid_w_ + gx] == 0) {
            current_color_ = PALETTE[rand_int(0, 7)];
            int idx = gy * grid_w_ + gx;
            occ_[idx] |= static_cast<uint8_t>(bit(d));
            cell_color_[idx] = current_color_;
            segments_.push_back({gx, gy, d, current_color_});
            redraw_cell(gx, gy);
            tip_gx_ = gx;
            tip_gy_ = gy;
            tip_dir_ = d;
            return;
        }
    }

    // Grid fully occupied — switch to undraw
    phase_ = UNDRAW;
    erased_count_ = 0;
    std::fill(erased_.begin(), erased_.end(), 0);
    std::fill(undraw_mask_.begin(), undraw_mask_.end(), 0);
    undraw_segments_.clear();
}

void PipeEffect::update(float dt) {
    if (grid_w_ == 0) return;

    if (phase_ == IDLE) {
        idle_timer_ -= dt;
        if (idle_timer_ <= 0.0f) {
            phase_ = DRAW;
            current_color_ = PALETTE[rand_int(0, 7)];
            seed_chain();
            dirty_ = true;
        }
        return;
    }

    timer_ += dt;
    float step_interval = steering_ ? std::max(interval_, 0.085f) : interval_;
    int steps = 0;
    while (timer_ >= step_interval && steps < 8) {
        timer_ -= step_interval;
        grow();
        ++steps;
    }
    if (timer_ >= step_interval)
        timer_ = 0.0f;
}

void PipeEffect::draw_pipe_cell(uint32_t* buf, int bw, int bh, int gx, int gy,
                                uint8_t mask, uint32_t color, float glow) {
    if (mask == 0) return;

    int x0 = cell_x0(gx);
    int x1 = cell_x1(gx);
    int y0 = cell_y0(gy);
    int y1 = cell_y1(gy);
    if (x1 <= x0 || y1 <= y0) return;

    float cx = (x0 + x1) * 0.5f;
    float cy = (y0 + y1) * 0.5f;
    float cw = static_cast<float>(x1 - x0);
    float ch = static_cast<float>(y1 - y0);
    float R = std::max(2.0f, std::min(cw, ch) * 0.34f);

    // Build centreline segments. Opposite connections are merged into one
    // full-cell segment so straight runs don't get a periodic bulge at every
    // cell centre; perpendicular connections stay as two half-segments whose
    // smooth-min union forms a rounded elbow.
    bool has_n = (mask & bit(Dir::N)) != 0;
    bool has_s = (mask & bit(Dir::S)) != 0;
    bool has_e = (mask & bit(Dir::E)) != 0;
    bool has_w = (mask & bit(Dir::W)) != 0;

    float sx[4], sy[4], tx[4], ty[4];
    int nseg = 0;
    if (has_n && has_s) {
        sx[nseg] = cx; sy[nseg] = static_cast<float>(y0);
        tx[nseg] = cx; ty[nseg] = static_cast<float>(y1);
        ++nseg;
    } else {
        if (has_n) {
            sx[nseg] = cx; sy[nseg] = cy;
            tx[nseg] = cx; ty[nseg] = static_cast<float>(y0);
            ++nseg;
        }
        if (has_s) {
            sx[nseg] = cx; sy[nseg] = cy;
            tx[nseg] = cx; ty[nseg] = static_cast<float>(y1);
            ++nseg;
        }
    }
    if (has_e && has_w) {
        sx[nseg] = static_cast<float>(x0); sy[nseg] = cy;
        tx[nseg] = static_cast<float>(x1); ty[nseg] = cy;
        ++nseg;
    } else {
        if (has_e) {
            sx[nseg] = cx; sy[nseg] = cy;
            tx[nseg] = static_cast<float>(x1); ty[nseg] = cy;
            ++nseg;
        }
        if (has_w) {
            sx[nseg] = cx; sy[nseg] = cy;
            tx[nseg] = static_cast<float>(x0); ty[nseg] = cy;
            ++nseg;
        }
    }
    if (nseg == 0) return;

    int br = static_cast<int>(color >> 16) & 0xFF;
    int bg = static_cast<int>(color >> 8) & 0xFF;
    int bb = static_cast<int>(color) & 0xFF;

    const float Lx = -0.45f, Ly = -0.55f, Lz = 0.70f;
    const float Hx = -0.246f, Hy = -0.300f, Hz = 0.929f;
    const float k = R * 0.9f;

    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            float fx = px + 0.5f;
            float fy = py + 0.5f;

            float best_d = 1e9f;
            float best_nx = cx, best_ny = cy;
            float sm = 1e9f;

            for (int s = 0; s < nseg; ++s) {
                float vx = tx[s] - sx[s];
                float vy = ty[s] - sy[s];
                float len2 = vx * vx + vy * vy;
                float t = len2 > 1e-6f
                              ? std::clamp(((fx - sx[s]) * vx + (fy - sy[s]) * vy) /
                                               len2,
                                           0.0f, 1.0f)
                              : 0.0f;
                float qx = sx[s] + vx * t;
                float qy = sy[s] + vy * t;
                float ddx = fx - qx;
                float ddy = fy - qy;
                float d = std::sqrt(ddx * ddx + ddy * ddy);
                if (d < best_d) {
                    best_d = d;
                    best_nx = qx;
                    best_ny = qy;
                }
                if (sm > 1e8f) {
                    sm = d;
                } else {
                    float h = std::clamp(0.5f + 0.5f * (d - sm) / k, 0.0f, 1.0f);
                    sm = d + (sm - d) * h - k * h * (1.0f - h);
                }
            }

            float d = sm;
            if (d > R + 0.75f) continue;

            float cov = std::clamp(R - d + 0.5f, 0.0f, 1.0f);
            float t = std::clamp(d / R, 0.0f, 1.0f);
            float nx = (fx - best_nx) / R;
            float ny = (fy - best_ny) / R;
            float nz = std::sqrt(std::max(0.0f, 1.0f - t * t));

            float diff = std::max(0.0f, nx * Lx + ny * Ly + nz * Lz);
            float shade_f = 0.36f + 0.80f * diff;
            float spec = std::pow(std::max(0.0f, nx * Hx + ny * Hy + nz * Hz),
                                  18.0f) * 0.55f;
            shade_f *= 1.0f - 0.30f * px::smoothstep((t - 0.72f) / 0.28f);
            float grain = 0.94f + 0.12f * px::hash2(px, py);

            int r = static_cast<int>(br * shade_f * grain + 255.0f * spec);
            int g = static_cast<int>(bg * shade_f * grain + 255.0f * spec);
            int b = static_cast<int>(bb * shade_f * grain + 255.0f * spec);

            if (glow > 0.0f) {
                r = static_cast<int>(r + 70.0f * glow);
                g = static_cast<int>(g + 45.0f * glow);
                b = static_cast<int>(b + 10.0f * glow);
            }

            uint32_t c = px::rgb(r, g, b);
            // Dark rim so tubes read cleanly against the dark background.
            float rim = px::smoothstep((d - (R - 1.0f)) / 1.2f);
            c = px::mix(c, px::rgb(8, 10, 16), rim * 0.55f);
            px::blend(buf, bw, bh, px, py, c, cov);
        }
    }
}

void PipeEffect::render(uint32_t* buffer, int width, int height) {
    if (grid_w_ == 0)
        resize(RENDER_W, RENDER_H);

    if (dirty_) {
        std::memcpy(cache_.data(), bg_.data(),
                    cache_.size() * sizeof(uint32_t));
        for (int gy = 0; gy < grid_h_; ++gy) {
            for (int gx = 0; gx < grid_w_; ++gx) {
                int idx = gy * grid_w_ + gx;
                if (occ_[idx])
                    draw_pipe_cell(cache_.data(), cache_w_, cache_h_, gx, gy,
                                   occ_[idx], cell_color_[idx]);
                if (undraw_mask_[idx])
                    draw_pipe_cell(cache_.data(), cache_w_, cache_h_, gx, gy,
                                   undraw_mask_[idx], UNDRAW_COLOR, 0.55f);
            }
        }
        dirty_ = false;
    }

    if (lut_w_ != width) {
        x_lut_.resize(width);
        for (int x = 0; x < width; ++x)
            x_lut_[x] = x * cache_w_ / width;
        lut_w_ = width;
    }

    for (int y = 0; y < height; ++y) {
        int sy = y * cache_h_ / height;
        const uint32_t* src = &cache_[static_cast<size_t>(sy) * cache_w_];
        uint32_t* dst = &buffer[static_cast<size_t>(y) * width];
        for (int x = 0; x < width; ++x)
            dst[x] = src[x_lut_[x]];
    }
}
