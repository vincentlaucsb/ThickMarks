#pragma once
#include "format.hpp"
#include "project.hpp"
#include <set>
namespace thickmarks {
struct Cell {
    std::string sheet;
    Pos pos;
    auto operator<=>(const Cell&) const = default;
};
struct Value {
    enum Type { Empty, Text, Boolean, Numeric, Fault } type = Empty;
    std::string text;
    Quantity number;
    Error error;
    std::optional<int> total;
    static std::optional<int> counterGoal(const Quantity&);
    std::string display(const Display& = {}) const;
};
struct Edit {
    Cell cell;
    std::string source, log;
    std::optional<Cut> record;
    std::optional<Sheet::Extent> trim;
};
std::string qualifier(std::string_view name);
class Book {
    struct Node {
        Program code;
        std::set<Cell> inputs;
        Value result;
        std::optional<int> current;
    };
    std::map<Cell, Node> nodes;
    std::map<Cell, std::set<Cell>> users;
    void compile(const Cell&);
    void calculate(const std::set<Cell>&);
    void run(const Cell&, Node&);
    std::vector<Cell> targets(const Cell&, const Token&) const;
    void rewrite(const std::function<std::string(const Document&, std::string_view)>&);

  public:
    Project project;
    std::vector<Cell> changed;
    size_t evaluations = 0;
    explicit Book(Project p = {});
    Document& doc(const std::string& id);
    const Document& doc(const std::string& id) const;
    Value value(const Cell&) const;
    std::string source(const Cell&) const;
    Edit input(const Cell&, std::string formula) const;
    enum class Step { Add, Subtract, Reset };
    Edit step(const Cell&, Step) const;
    std::string display(const Cell&) const;
    Variables variables(std::string_view source) const;
    void rebuild();
    std::vector<Edit> apply(const std::vector<Edit>&);
    void alias(const Cell&, const std::string&);
    void rename(const std::string& id, const std::string& title);
    void structure(const std::string& id, bool rows, int index, bool remove);
    void moveColumn(const std::string&, int from, int to);
    void move(const Cell&, Pos to, int height = 1, int width = 1);
    static std::string copied(std::string source, Pos delta);
};
} // namespace thickmarks
