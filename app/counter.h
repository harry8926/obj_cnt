#pragma once
#include <vector>
#include <algorithm>
#include <cstdlib>

struct Point {
    int x, y;
    Point(int a = 0, int b = 0) : x(a), y(b) {}
};
struct Track {
    Point p, v;
    int side, miss;
    Track(Point a, int s) : p(a), side(s), miss(0) {}
};
struct Match {
    int i, j, d;
    Match(int a, int b, int c) : i(a), j(b), d(c) {}
    bool operator<(const Match &b) const { return d < b.d; }
};
class Counter {
    int side(Point p) const {
        int d = (direction < 2 ? p.y : p.x) - line;
        return d > 3 ? 1 : d < -3 ? -1 : 0;
    }
    void track(const std::vector<Point> &points) {
        std::vector<Match> pairs;
        int n = (int)tracks.size(), m = (int)points.size();
        for (int i = 0; i < n; ++i) {
            Track &t = tracks[i];
            int dt = t.miss + 1;
            for (int j = 0; j < m; ++j) {
                int dx = points[j].x - t.p.x - t.v.x * dt, dy = points[j].y - t.p.y - t.v.y * dt;
                int d = dx * dx + dy * dy;
                if (d < 32 * 32 * dt)
                    pairs.push_back(Match(i, j, d));
            }
        }
        std::sort(pairs.begin(), pairs.end());
        std::vector<bool> used(n), taken(m);
        for (size_t k = 0; k < pairs.size(); ++k) {
            int i = pairs[k].i, j = pairs[k].j;
            if (used[i] || taken[j])
                continue;
            used[i] = true;
            taken[j] = true;
            Track &t = tracks[i];
            Point p = points[j];
            int s = side(p);
            if (s && t.side && s != t.side) {
                if (s == (direction % 2 ? 1 : -1))
                    ++in;
                else
                    ++out;
            }
            if (s)
                t.side = s;
            t.v = Point((p.x - t.p.x) / (1 + t.miss), (p.y - t.p.y) / (1 + t.miss));
            t.p = p;
            t.miss = 0;
        }
        for (int i = n - 1; i >= 0; --i)
            if (!used[i] && ++tracks[i].miss > 4)
                tracks.erase(tracks.begin() + i);
        for (int j = 0; j < m; ++j)
            if (!taken[j])
                tracks.push_back(Track(points[j], side(points[j])));
    }

  public:
    enum { W = 640, H = 360, N = W * H };
    int direction, line, in, out;
    std::vector<Track> tracks;
    Counter() : direction(1), line(H / 2), in(0), out(0) {}
    void reset() {
        tracks.clear();
        in = out = 0;
    }
    void detections(const std::vector<Point> &centers) { track(centers); }
};
