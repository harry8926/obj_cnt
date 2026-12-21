#pragma once
#include "counter.h"
#include <string>
#include <cstring>

// One prototype per rectangle. The 6x6 grid retains spatial colour information.
struct Sample {
    enum { Grid = 6, Length = Grid * Grid * 3 };
    int w, h;
    unsigned char pixels[Length];
    enum { Embedding = 5 * 64 };
    std::vector<float> embedding;
    bool valid() const { return w >= 18 && h >= 18 && w <= Counter::W && h <= Counter::H; }
};
struct Category {
    int id;
    std::string name, note;
    std::vector<Sample> samples;
    Category() : id(0) {}
};
struct Box {
    int x, y, w, h, kind, error;
    bool operator<(const Box &b) const { return error < b.error; }
    bool overlaps(const Box &b) const {
        int dx = (std::min)(x + w, b.x + b.w) - (std::max)(x, b.x);
        int dy = (std::min)(y + h, b.y + b.h) - (std::max)(y, b.y);
        return dx > 0 && dy > 0 && dx * dy * 2 > (std::min)(w * h, b.w * b.h);
    }
};
class Matcher {
    enum { Stride = Counter::W + 1 };
    struct RGBSum {
        int c[3];
    };
    std::vector<RGBSum> integral;
    struct Cell {
        int a, b, c, d, area;
    };
    void layout(int w, int h, Cell *cells) {
        for (int i = 0; i < 36; i++) {
            // Visit the center and distant cells early to reject poor matches.
            int k = (14 + 17 * i) % 36;
            int x = k % 6, y = k / 6;
            int l = x * w / 6, r = (x + 1) * w / 6, t = y * h / 6, b = (y + 1) * h / 6;
            Cell &z = cells[i];
            z.a = t * Stride + l;
            z.b = t * Stride + r;
            z.c = b * Stride + l;
            z.d = b * Stride + r;
            z.area = (b - t) * (r - l);
        }
    }
    int compare(int start, const Cell *cells, const unsigned char *model, int limit,
                unsigned char *learn) const {
        const RGBSum *p = &integral[start];
        int error = 0;
        for (int i = 0; i < 36; i++) {
            const Cell &z = cells[i];
            for (int j = 0; j < 3; j++) {
                int avg = (p[z.d].c[j] + p[z.a].c[j] - p[z.b].c[j] - p[z.c].c[j]) / z.area;
                if (learn)
                    *learn++ = (unsigned char)avg;
                else {
                    int diff = avg - *model++;
                    error += diff * diff;
                }
            }
            if (error > limit)
                break;
        }
        return error;
    }

  public:
    Matcher() : integral((Counter::H + 1) * Stride) {}
    void prepare(const unsigned char *frame) {
        for (int y = 1; y <= Counter::H; y++) {
            int row[3] = {0};
            RGBSum *p = &integral[y * Stride + 1];
            for (int x = 0; x < Counter::W; x++, p++, frame += 4)
                for (int j = 0; j < 3; j++) {
                    row[j] += frame[j];
                    p->c[j] = row[j] + p[-Stride].c[j];
                }
        }
    }
    bool learn(int x, int y, int w, int h, Sample &s) {
        s.embedding.clear();
        s.w = w;
        s.h = h;
        if (!s.valid() || x < 0 || y < 0 || x > Counter::W - w || y > Counter::H - h)
            return false;
        Cell cells[36];
        layout(w, h, cells);
        compare(y * Stride + x, cells, NULL, 0, s.pixels);
        return true;
    }
    void detect(const std::vector<Category> &types, int quality, std::vector<Box> &result) {
        std::vector<Box> candidates;
        int tolerance = (100 - quality) * 2;
        int limit = tolerance * tolerance * Sample::Length;
        result.clear();
        for (size_t t = 0; t < types.size(); t++)
            for (size_t k = 0; k < types[t].samples.size(); k++) {
                const Sample &s = types[t].samples[k];
                for (int scale = 8; scale <= 12; scale += 2) {
                    int w = s.w * scale / 10, h = s.h * scale / 10;
                    if (w > Counter::W || h > Counter::H)
                        continue;
                    Cell cells[36];
                    layout(w, h, cells);
                    int sx = (std::max)(2, w / 12), sy = (std::max)(2, h / 12);
                    // Keep one local minimum per half-window tile before global suppression.
                    int columns = 1 + Counter::W / (w / 2);
                    std::vector<int> best(columns * (1 + Counter::H / (h / 2)), -1);
                    for (int y = 0;; y = (std::min)(y + sy, Counter::H - h)) {
                        for (int x = 0;; x = (std::min)(x + sx, Counter::W - w)) {
                            int &slot = best[y / (h / 2) * columns + x / (w / 2)];
                            int bound = slot < 0 ? limit : candidates[slot].error - 1;
                            int e = compare(y * Stride + x, cells, s.pixels, bound, NULL);
                            if (e <= bound) {
                                Box hit = {x, y, w, h, (int)t, e};
                                if (slot < 0) {
                                    slot = (int)candidates.size();
                                    candidates.push_back(hit);
                                } else
                                    candidates[slot] = hit;
                            }
                            if (x + w == Counter::W)
                                break;
                        }
                        if (y + h == Counter::H)
                            break;
                    }
                }
            }
        std::sort(candidates.begin(), candidates.end());
        for (size_t i = 0; i < candidates.size() && result.size() < 256; i++) {
            size_t j = 0;
            while (j < result.size() && !result[j].overlaps(candidates[i]))
                j++;
            if (j == result.size())
                result.push_back(candidates[i]);
        }
    }
};
struct Session {
    std::vector<Counter> counters;
    void reset(size_t n, const Counter &total) {
        counters.assign(n, Counter());
        for (size_t i = 0; i < n; i++) {
            counters[i].line = total.line;
            counters[i].direction = total.direction;
        }
    }
    void count(const std::vector<Box> &boxes, Counter &total) {
        total.in = total.out = 0;
        for (size_t i = 0; i < counters.size(); i++) {
            std::vector<Point> centers;
            for (size_t j = 0; j < boxes.size(); j++) {
                const Box &b = boxes[j];
                if (b.kind == (int)i)
                    centers.push_back(Point(b.x + b.w / 2, b.y + b.h / 2));
            }
            counters[i].detections(centers);
            total.in += counters[i].in;
            total.out += counters[i].out;
        }
    }
};
