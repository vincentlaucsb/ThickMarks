#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thickmarks/format.hpp>
#include <vector>

import csv.reader;

namespace {
struct Calculation {
    // Reverse the CSV column order to exercise name-based binding.
    std::string expected;
    std::string expression;
};

template <class Source> std::vector<Calculation> loadCases(Source& source) {
    csv::CSVFormat format;
    format.delimiter(',').header_row(0).variable_columns(csv::VariableColumnPolicy::THROW);
    csv::CSVReader reader{source, format};
    std::set<std::string> headers;
    for (const auto& name : reader.get_col_names())
        if (!headers.insert(name).second)
            throw std::runtime_error("Duplicate CSV header: " + name);
    auto rows = std::vector<Calculation>(reader);
    if (rows.empty())
        throw std::runtime_error("CSV contains no calculations");
    return rows;
}
} // namespace

TEST_CASE("CSV fixtures cannot hide failed calculations", "[csv]") {
    for (auto text : {"expression,expected,expected\n1+1,3,2\n",
                      "wrong header\nexpression,expected\n1+1,2\n2+2,4\n",
                      "expression,expected\n1+1,2\n2+2\n", "expression,expected\n1+1,2,3\n",
                      "expression,answer\n1+1,2\n", "expression,expected\n"}) {
        CAPTURE(text);
        std::istringstream source(text);
        CHECK_THROWS(loadCases(source));
    }
    std::istringstream valid("expected,expression\r\n2,1+1");
    auto rows = loadCases(valid);
    REQUIRE(rows.size() == 1);
    CHECK(rows.front().expression == "1+1");
    CHECK(rows.front().expected == "2");
}

TEST_CASE("Exact calculations from calculations.csv", "[csv]") {
    const auto& row = GENERATE(from_range(loadCases("calculations.csv")));
    CAPTURE(row.expression, row.expected);
    auto result = thickmarks::evaluate(row.expression);
    if (!result)
        FAIL(result.error().message);
    CHECK(result->value.exact());
    CHECK(thickmarks::format(*result) == row.expected);
}
