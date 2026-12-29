#include "vx.hpp"
namespace vx {
List lines(const string &s) {
  List result;
  size_t start = 0;
  for (size_t i = 0; i < s.size(); ++i)
    if (s[i] == '\n') {
      result.push_back(s.substr(start, i - start + 1));
      start = i + 1;
    }
  if (start < s.size())
    result.push_back(s.substr(start));
  return result;
}
bool binary(const string &s) { return s.find('\0') != string::npos; }
Edits edits(const List &a, const List &b) {
  size_t n = a.size(), m = b.size(), stride = m + 1;
  require((n + 1) <= 8000000 / stride, "LCS exceeds 8 million cells");
  std::vector<unsigned> table((n + 1) * stride);
  auto cell = [&](size_t i, size_t j) -> unsigned & {
    return table[i * stride + j];
  };
  for (size_t i = n; i-- > 0;)
    for (size_t j = m; j-- > 0;)
      cell(i, j) = a[i] == b[j] ? 1 + cell(i + 1, j + 1)
                                : std::max(cell(i + 1, j), cell(i, j + 1));
  Edits result;
  size_t i = 0, j = 0;
  while (i < n || j < m) {
    if (i < n && j < m && a[i] == b[j]) {
      ++i;
      ++j;
      continue;
    }
    Edit e{i, i, {}};
    while ((i < n || j < m) && !(i < n && j < m && a[i] == b[j])) {
      if (j == m || (i < n && cell(i + 1, j) >= cell(i, j + 1)))
        ++i;
      else
        e.insert.push_back(b[j++]);
    }
    e.end = i;
    result.push_back(e);
  }
  return result;
}
void render(string oldText, string newText) {
  if (binary(oldText) || binary(newText)) {
    std::cout << "Binary files differ\n";
    return;
  }
  auto a = lines(oldText);
  size_t i = 0, j = 0;
  auto print = [](char sign, size_t num, const string &line) {
    std::cout << sign << num << " " << line;
    if (line.back() != '\n')
      std::cout << "\n\\ No newline\n";
  };
  for (auto &e : edits(a, lines(newText))) {
    while (i < e.begin) {
      if (i + 3 >= e.begin)
        print(' ', i + 1, a[i]);
      ++i;
      ++j;
    }
    while (i < e.end) {
      print('-', i + 1, a[i]);
      ++i;
    }
    for (auto &line : e.insert)
      print('+', ++j, line);
  }
  for (size_t k = i; k < a.size() && k < i + 3; ++k)
    print(' ', k + 1, a[k]);
}
void diff(const Repo &r, List args) {
  Map a, b;
  bool disk = args.size() == 1;
  if (disk) {
    a = indexOf(r);
    b = working(r, a);
    for (auto it = b.begin(); it != b.end();)
      if (!a.count(it->first))
        it = b.erase(it);
      else
        ++it;
  } else if (args == List{"diff", "--staged"}) {
    a = snapshot(r, head(r));
    b = indexOf(r);
  } else if (args.size() == 3) {
    a = snapshot(r, resolve(r, args[1]));
    b = snapshot(r, resolve(r, args[2]));
  } else if (args.size() == 2 && args[0] == "show") {
    auto id = resolve(r, args[1]);
    display(r, id, "");
    a = snapshot(r, value(commit(r, id), "parent"));
    b = snapshot(r, id);
  } else
    throw std::runtime_error("invalid diff arguments");
  for (auto &k : keys(a, b))
    if (value(a, k) != value(b, k)) {
      std::cout << (!a.count(k)   ? "Added "
                    : !b.count(k) ? "Deleted "
                                  : "Modified ")
                << k << "\n";
      render(a.count(k) ? get(r, a.at(k), "blob") : "",
             b.count(k) ? (disk ? read(safe(r, k)) : get(r, b.at(k), "blob"))
                        : "");
    }
}
} // namespace vx
