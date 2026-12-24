#include "ink.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>
#include <iostream>
using namespace thickmarks;
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    QFile file(QString::fromLocal8Bit(argv[1]));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return 1;
    InkBatch input;
    for (auto stroke : QJsonDocument::fromJson(file.readAll()).array()) {
        auto& points = input.emplace_back();
        for (auto p : stroke.toArray()) {
            auto pair = p.toArray();
            if (pair.size() != 2 || !pair[0].isDouble() || !pair[1].isDouble() ||
                std::abs(pair[0].toDouble()) > 1e6 || std::abs(pair[1].toDouble()) > 1e6)
                return 1;
            points.push_back({float(pair[0].toDouble()), float(pair[1].toDouble())});
        }
        if (points.empty())
            return 1;
    }
    if (input.empty())
        return 1;
    auto result = recognizeInk(input, false);
    for (auto& name : result.installed)
        std::cout << "Recognizer: " << name << "\n";
    std::cout << result.words.size() << " words. " << result.message << "\n";
    if (qEnvironmentVariableIsSet("THICKMARKS_SHOW_FIXTURE"))
        std::cout << result.phrase() << "\n";
    if (result.installed.empty() && result.message.starts_with("No recognizer"))
        return 77;
    return result.phrase().empty() ? 1 : 0;
}
