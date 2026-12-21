#pragma once
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif
#include "model.h"
#include <cmath>
#include "../third_party/ai/onnxruntime_c_api.h"

class Yolo {
    enum {
        S = 384,
        Height = 224,
        Plane = S * Height,
        Anchors = 1764,
        Pad = 4,
        Cols = S / 8,
        Rows = Height / 8,
        MapSize = Cols * Rows
    };
    const OrtApi *api;
    OrtEnv *env;
    OrtSession *session;
    OrtValue *input, *output, *neck;
    std::vector<float> pixels, results, maps;
#ifdef _WIN32
    HMODULE dll;
#endif
    Yolo(const Yolo &);
    Yolo &operator=(const Yolo &);
    bool ok(OrtStatus *status) {
        if (!status)
            return true;
        api->ReleaseStatus(status);
        return false;
    }
    void clear() {
        if (input)
            api->ReleaseValue(input);
        if (neck)
            api->ReleaseValue(neck);
        if (output)
            api->ReleaseValue(output);
        if (session)
            api->ReleaseSession(session);
        if (env)
            api->ReleaseEnv(env);
        input = output = neck = NULL;
        session = NULL;
        env = NULL;
    }
    bool run() {
        const char *names[] = {"images"}, *outNames[] = {"output0", "/model.16/cv2/act/Mul_output_0"};
        OrtValue *outputs[] = {output, neck};
        const OrtValue *values[] = {input};
        return ok(api->Run(session, NULL, names, values, 1, outNames, 2, outputs));
    }

  public:
    Yolo() : api(NULL), env(NULL), session(NULL), input(NULL), output(NULL), neck(NULL) {
#ifdef _WIN32
        dll = NULL;
#endif
    }
    ~Yolo() {
        clear();
#ifdef _WIN32
        if (dll)
            FreeLibrary(dll);
#endif
    }
    bool load(const ORTCHAR_T *path) {
        if (session)
            return true;
#ifdef _WIN32
        std::wstring name(path);
        name = name.substr(0, name.find_last_of(L"\\/") + 1) + L"onnxruntime.dll";
        if (!dll)
            dll = LoadLibraryExW(name.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!dll)
            return false;
        typedef const OrtApiBase *(ORT_API_CALL * GetBase)();
        GetBase getBase = reinterpret_cast<GetBase>(GetProcAddress(dll, "OrtGetApiBase"));
        if (!getBase)
            return false;
        api = getBase()->GetApi(ORT_API_VERSION);
#else
        api = OrtGetApiBase()->GetApi(ORT_API_VERSION);
#endif
        if (!api)
            return false;
        pixels.assign(Plane * 3, 114.f / 255);
        results.resize(84 * Anchors);
        maps.resize(64 * MapSize);
        OrtSessionOptions *options = NULL;
        OrtMemoryInfo *memory = NULL;
        const int64_t inShape[] = {1, 3, Height, S}, outShape[] = {1, 84, Anchors},
                      neckShape[] = {1, 64, Rows, Cols};
        bool valid =
            ok(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "ObjCnt", &env)) &&
            ok(api->CreateSessionOptions(&options)) && ok(api->SetIntraOpNumThreads(options, 2)) &&
            ok(api->CreateSession(env, path, options, &session)) &&
            ok(api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &memory)) &&
            ok(api->CreateTensorWithDataAsOrtValue(memory, &pixels[0], pixels.size() * sizeof(float), inShape,
                                                   4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &input)) &&
            ok(api->CreateTensorWithDataAsOrtValue(memory, &results[0], results.size() * sizeof(float),
                                                   outShape, 3, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,
                                                   &output)) &&
            ok(api->CreateTensorWithDataAsOrtValue(memory, &maps[0], maps.size() * sizeof(float), neckShape,
                                                   4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &neck)) &&
            run();
        if (memory)
            api->ReleaseMemoryInfo(memory);
        if (options)
            api->ReleaseSessionOptions(options);
        if (!valid)
            clear();
        return valid;
    }
    bool infer(const unsigned char *bgra) {
        if (!session)
            return false;
        for (int y = 0; y < Height - 2 * Pad; y++)
            for (int x = 0; x < S; x++) {
                int k = (Pad + y) * S + x;
                const unsigned char *p = bgra + 4 * (((y * 5 + 2) / 3) * Counter::W + (x * 5 + 2) / 3);
                for (int j = 0; j < 3; j++)
                    pixels[k + j * Plane] = p[2 - j] / 255.f;
            }
        if (!run())
            return false;
        // Center each channel over the unpadded image to reduce shared background response.
        for (int k = 0; k < 64; k++) {
            float *p = &maps[k * MapSize];
            float mean = 0;
            for (int j = Cols; j < MapSize - Cols; j++)
                mean += p[j];
            mean /= MapSize - 2 * Cols;
            for (int j = 0; j < MapSize; j++)
                p[j] -= mean;
        }
        return true;
    }
    // Bilinear sampling on the YOLO P3 map, preserving quadrant layout.
    bool describe(float x, float y, float w, float h, float *out) const {
        x *= .6f;
        y *= .6f;
        w *= .6f;
        h *= .6f;
        float norm = 0;
        for (int p = 0; p < 5; p++) {
            float u = (x + (p == 4 ? 0 : (p % 2 ? 1 : -1) * w * .25f)) / 8 - .5f;
            float v = (y + Pad + (p == 4 ? 0 : (p > 1 ? 1 : -1) * h * .25f)) / 8 - .5f;
            u = (std::max)(0.f, (std::min)(Cols - 1.001f, u));
            v = (std::max)(0.f, (std::min)(Rows - 1.001f, v));
            int a = (int)u, b = (int)v;
            u -= a;
            v -= b;
            const float *f = &maps[b * Cols + a];
            for (int j = 0; j < 64; j++) {
                float value =
                    (1 - v) * ((1 - u) * f[0] + u * f[1]) + v * ((1 - u) * f[Cols] + u * f[Cols + 1]);
                *out++ = value;
                norm += value * value;
                if (j < 63)
                    f += MapSize;
            }
        }
        if (!(norm > 1e-8f && norm < 1e10f))
            return false;
        norm = 1.f / std::sqrt(norm);
        for (int j = 0; j < Sample::Embedding; j++)
            *--out *= norm;
        return true;
    }
    bool learn(const unsigned char *frame, int left, int top, Sample &s) {
        s.embedding.clear();
        if (!s.valid() || !infer(frame))
            return false;
        s.embedding.resize(Sample::Embedding);
        return describe(left + s.w * .5f, top + s.h * .5f, (float)s.w, (float)s.h, &s.embedding[0]);
    }
    bool detect(const unsigned char *frame, const std::vector<Category> &types, int threshold,
                std::vector<Box> &boxes) {
        boxes.clear();
        if (!infer(frame))
            return false;
        std::vector<Box> candidates;
        for (int i = 0; i < Anchors; i++) {
            float x = results[i] / .6f, y = (results[i + Anchors] - Pad) / .6f,
                  w = results[i + 2 * Anchors] / .6f, h = results[i + 3 * Anchors] / .6f;
            if (!(x >= 0 && x < Counter::W && y >= 0 && y < Counter::H && w >= 10 && w <= Counter::W &&
                  h >= 10 && h <= Counter::H))
                continue;
            float query[Sample::Embedding];
            bool ready = false;
            int kind = -1;
            float best = threshold * .01f;
            for (size_t t = 0; t < types.size(); t++)
                for (size_t k = 0; k < types[t].samples.size(); k++) {
                    const Sample &s = types[t].samples[k];
                    if (s.embedding.size() != Sample::Embedding || w < s.w * .45f || w > s.w * 2 ||
                        h < s.h * .45f || h > s.h * 2)
                        continue;
                    if (!ready) {
                        if (!describe(x, y, w, h, query))
                            continue;
                        ready = true;
                    }
                    float score = 0;
                    for (int j = 0; j < Sample::Embedding; j++)
                        score += query[j] * s.embedding[j];
                    if (score >= best) {
                        kind = (int)t;
                        best = score;
                    }
                }
            if (kind >= 0) {
                int left = (std::max)(0, (int)(x - w / 2)), top = (std::max)(0, (int)(y - h / 2));
                Box hit = {left,
                           top,
                           (std::min)((int)Counter::W, (int)(x + w / 2)) - left,
                           (std::min)((int)Counter::H, (int)(y + h / 2)) - top,
                           kind,
                           (int)((1 - best) * 100000)};
                candidates.push_back(hit);
            }
        }
        std::sort(candidates.begin(), candidates.end());
        for (size_t i = 0; i < candidates.size() && boxes.size() < 256; i++) {
            size_t j = 0;
            while (j < boxes.size() && !boxes[j].overlaps(candidates[i]))
                j++;
            if (j == boxes.size())
                boxes.push_back(candidates[i]);
        }
        return true;
    }
};
