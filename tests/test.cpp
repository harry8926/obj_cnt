#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../app/log.h"
#include "../app/yolo.h"
#include <cassert>
#include <cstdio>
static unsigned char clip(int n) { return (unsigned char)(n < 0 ? 0 : n > 255 ? 255 : n); }
static void step(FILE *video, std::vector<unsigned char> &image) {
    char line[80];
    assert(fgets(line, sizeof(line), video) && !strncmp(line, "FRAME", 5));
    std::vector<unsigned char> data(86400);
    assert(fread(&data[0], 1, data.size(), video) == data.size());
    for (int y = 0; y < 360; y++)
        for (int x = 0; x < 640; x++) {
            int offset = y / 4 * 160 + x / 4;
            int lum = 298 * (data[y / 2 * 320 + x / 2] - 16), u = data[57600 + offset] - 128,
                v = data[72000 + offset] - 128;
            unsigned char *p = &image[(y * 640 + x) * 4];
            p[0] = clip((lum + 516 * u + 128) >> 8);
            p[1] = clip((lum - 100 * u - 208 * v + 128) >> 8);
            p[2] = clip((lum + 409 * v + 128) >> 8);
        }
}
int main() {
    Log db;
    assert(db.open(":memory:"));
    FILE *f = fopen("tests/examples.bmp", "rb");
    unsigned char head[54];
    assert(f && fread(head, 1, 54, f) == 54 && head[28] == 24);
    std::vector<unsigned char> frame(Counter::N * 4);
    for (int y = 359; y >= 0; y--)
        for (int x = 0; x < 640; x++)
            assert(fread(&frame[(y * 640 + x) * 4], 1, 3, f) == 3);
    fclose(f);
    Yolo yolo;
    assert(yolo.load(ORT_TSTR("third_party/ai/runtime/yolo11n.onnx")));
    Matcher model;
    model.prepare(&frame[0]);
    Sample s;
    assert(!model.learn(-1, 0, 64, 64, s) && !model.learn(0, 0, 5, 8, s));
    assert(model.learn(88, 80, 64, 64, s));
    assert(yolo.learn(&frame[0], 88, 80, s));
    Category c;
    c.name = "Parcel";
    c.note = "Orange";
    assert(db.saveCategory(c, &s) && !db.saveCategory(c, &s));
    assert(model.learn(288, 216, 64, 64, s));
    assert(yolo.learn(&frame[0], 288, 216, s));
    c.name = "Ring";
    c.note = "Mint";
    assert(db.saveCategory(c, &s));
    std::vector<Category> types;
    assert(db.load(types) && types.size() == 2);
    c = types[1];
    c.note = "Test note";
    assert(db.saveCategory(c, NULL) && db.saveCategory(c, &s));
    assert(db.load(types) && types[1].samples.size() == 2 && types[1].note == c.note);
    Counter total;
    Session session;
    session.reset(types.size(), total);
    Session ys;
    Counter yt;
    ys.reset(types.size(), yt);
    int hits = 0;
    f = fopen("tests/crossings.y4m", "rb");
    char line[128];
    assert(f && fgets(line, sizeof(line), f));
    std::vector<Box> boxes;
    int correct = 0;
    for (int n = 0; n < 120; ++n) {
        step(f, frame);
        model.prepare(&frame[0]);
        model.detect(types, 82, boxes);
        if (boxes.size() == 3)
            ++correct;
        session.count(boxes, total);
        assert(yolo.detect(&frame[0], types, 82, boxes));
        ys.count(boxes, yt);
        if (boxes.size() == 3)
            hits++;
        int parcels = 0, rings = 0;
        for (size_t j = 0; j < boxes.size(); ++j) {
            if (boxes[j].kind == 0)
                ++parcels;
            if (boxes[j].kind == 1)
                ++rings;
        }
        assert(parcels == 2 && rings == 1);
    }
    fclose(f);
    printf("YOLO %d/120: %d/%d and %d/%d\n", hits, ys.counters[0].in, ys.counters[0].out, ys.counters[1].in,
           ys.counters[1].out);
    assert(hits == 120 && ys.counters[0].in == 2 && ys.counters[0].out == 0 && ys.counters[1].in == 0 &&
           ys.counters[1].out == 1);
    std::fill(frame.begin(), frame.end(), 0);
    assert(yolo.detect(&frame[0], types, 82, boxes) && boxes.empty());
    printf("Video: 3 objects in %d/120 frames, parcel %d/%d and ring %d/%d IN/OUT\n", correct,
           session.counters[0].in, session.counters[0].out, session.counters[1].in, session.counters[1].out);
    fflush(stdout);
    assert(correct == 120 && total.in == 2 && total.out == 1 && session.counters[0].in == 2 &&
           session.counters[1].out == 1);
    Record r;
    r.start = "start";
    r.end = "end";
    r.source = "demo";
    r.direction = "Down";
    assert(db.saveSession(r, types, ys));
    std::vector<Record> logs;
    assert(db.read(logs) && logs.size() == 2 && logs[0].kind == "Ring" && logs[0].outgoing == 1);
    logs[0].note = "checked";
    logs[0].incoming = 3;
    assert(db.write(logs[0]) && db.write(logs[1], true));
    c.name = "Updated";
    assert(db.saveCategory(c, NULL) && db.eraseCategory(c.id));
    assert(db.load(types) && types.size() == 1);
    assert(db.read(logs) && logs.size() == 1 && logs[0].incoming == 3 && logs[0].kind == "Ring" &&
           logs[0].note == "checked");
    for (int dir = 0; dir < 4; ++dir) {
        Counter count;
        count.direction = dir;
        count.line = 100;
        for (int p = 80; p <= 120; p += 4)
            count.detections(std::vector<Point>(1, Point(p, p)));
        assert(count.in == dir % 2 && count.out == 1 - dir % 2);
    }
    s.embedding.clear();
    assert(db.saveCategory(types[0], &s));
    assert(db.load(types) && types[0].samples.back().embedding.empty() &&
           types[0].samples.front().embedding.size() == Sample::Embedding);
    puts("PASS training, type management, tracking, direction and SQLite logs");
}
