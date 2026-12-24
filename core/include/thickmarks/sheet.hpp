#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
namespace thickmarks {
struct Pos {
    int row = 0, col = 0;
    auto operator<=>(const Pos&) const = default;
};
struct Address {
    Pos pos;
    bool fixedRow = false, fixedCol = false;
    std::string str() const;
};
std::string column(int);
std::string label(Pos);
std::optional<Address> address(std::string_view);
struct Dialect {
    std::string separator = ",", quote = "\"", newline = "\n";
    bool bom = false, terminated = false;
};
class Sheet {
    struct Storage;
    std::unique_ptr<Storage> data;
    std::vector<int> widths;
    Dialect style;

  public:
    explicit Sheet(std::string_view bytes = {}, Dialect dialect = {});
    ~Sheet();
    int rows() const;
    int cols() const;
    const Dialect& dialect() const {
        return style;
    }
    std::string raw(Pos) const;
    struct Extent {
        int rows, cols, width;
    };
    Extent extent(int row) const;
    void trim(int row, Extent previous);
    void set(Pos, const std::string&);
    void structure(bool rows, int at, bool remove);
    using Renderer = std::function<std::string(Pos)>;
    std::string csv(Renderer render = {}) const;
    static std::string serialize(int rows, const std::function<int(int)>& columns, const Renderer&,
                                 Dialect);
};
} // namespace thickmarks
