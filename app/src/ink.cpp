#include "ink.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Input.Inking.h>

namespace thickmarks {
std::string InkResult::phrase() const {
    std::string s;
    for (auto& word : words)
        if (!word.candidates.empty() && !word.candidates.front().empty()) {
            if (!s.empty())
                s += ' ';
            s += word.candidates.front();
        }
    return s;
}
namespace {
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::UI::Input::Inking;
struct Apartment {
    Apartment() {
        init_apartment(apartment_type::multi_threaded);
    }
    ~Apartment() {
        uninit_apartment();
    }
};
void run(const InkBatch& input, const std::atomic_bool& cancelled, InkResult& result) {
    // A second lasso or tab switch can supersede an in-flight request. Keep
    // Windows Ink sessions serialized, including their COM teardown.
    static std::mutex sessions;
    std::lock_guard lock(sessions);
    if (cancelled)
        return;
    Apartment apartment;
    InkRecognizerContainer engine;
    auto available = engine.GetRecognizers();
    InkRecognizer english{nullptr};
    for (auto&& item : available) {
        auto name = to_string(item.Name());
        result.installed.push_back(name);
        if (name.find("English") != std::string::npos &&
            (!english || name.find("US") != std::string::npos))
            english = item;
    }
    if (!available.Size()) {
        result.message =
            "No recognizer. Type a label or install Windows handwriting for your language.";
        return;
    }
    if (english)
        engine.SetDefaultRecognizer(english);
    if (input.empty() || cancelled)
        return;
    float left = 1e7f, top = 1e7f, bottom = -1e7f;
    for (auto& stroke : input)
        for (auto p : stroke) {
            left = std::min(left, p.x);
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
    const float scale = std::clamp(64.f / std::max(1.f, bottom - top), 0.01f, 10.f);
    InkStrokeBuilder builder;
    InkStrokeContainer batch;
    for (auto& stroke : input) {
        if (stroke.empty())
            continue;
        std::vector<Point> points;
        for (auto p : stroke)
            points.emplace_back(20 + (p.x - left) * scale, 20 + (p.y - top) * scale);
        if (points.size() == 1)
            points.push_back({points[0].X + 0.01f, points[0].Y});
        batch.AddStroke(builder.CreateStroke(points));
    }
    auto operation = engine.RecognizeAsync(batch, InkRecognitionTarget::All);
    auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (operation.Status() == AsyncStatus::Started) {
        // Cancel is asynchronous. Keep the batch and recognizer alive until
        // completion, and discard superseded replies without interrupting Ink.
        if (std::chrono::steady_clock::now() > limit) {
            operation.Cancel();
            try {
                operation.get();
            } catch (const hresult_canceled&) {
                // Expected when the native recognizer accepts the timeout.
            }
            result.message = "Recognition stopped. Retry or type a label.";
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    if (cancelled)
        return;
    auto words = operation.GetResults();
    for (auto&& word : words) {
        auto b = word.BoundingRect();
        InkWord w{left + (b.X - 20) / scale, top + (b.Y - 20) / scale, b.Width / scale,
                  b.Height / scale};
        for (auto&& s : word.GetTextCandidates()) {
            if (w.candidates.size() == 8)
                break;
            if (!s.empty())
                w.candidates.push_back(to_string(s));
        }
        if (!w.candidates.empty())
            result.words.push_back(std::move(w));
    }
    std::stable_sort(result.words.begin(), result.words.end(),
                     [](auto& a, auto& b) { return a.x < b.x; });
    if (result.words.empty())
        result.message = "No words found. Try a closer lasso or type the label.";
}
} // namespace
InkResult recognizeInk(const InkBatch& input, const std::atomic_bool& cancelled) {
    InkResult result;
    try {
        run(input, cancelled, result);
    } catch (...) {
        result.words.clear();
        result.message =
            "Recognition failed. Type a label or check Windows handwriting language support.";
    }
    return result;
}
} // namespace thickmarks
