#pragma once
#include "book.hpp"
namespace thickmarks {
using Mapping = std::map<std::string, int>;
void mapView(Document&, std::string name, std::string type, Mapping, bool header,
             bool addCompletion = false);
void identifyRows(Document&);
struct Progress {
    int done = 0, required = 1;
    bool computed = false;
    std::string dimensions, description, fence, warning, error;
    bool complete() const {
        return done == required && warning.empty() && error.empty();
    }
};
struct Projection {
    const Book& book;
    const Document& document;
    const View& view;
    Mapping columns;
    std::map<std::string, int> rows;
    std::vector<std::string> order;
    Projection(const Book&, const Document&, const View&);
    Cell target(const std::string& row, const std::string& role) const;
    std::string text(const std::string& row, const std::string& role) const;
    Progress progress(const std::string& row) const;
    Edit count(const std::string& row, const std::string& action) const;
    Edit edit(const std::string& row, const std::string& role, std::string value) const;
};
} // namespace thickmarks
