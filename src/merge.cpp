#include "vx.hpp"
namespace vx {
string ancestor(const Repo &r, string left, string right) {
  auto a = history(r, left), b = history(r, right);
  std::set<string> common, older;
  std::set<string> ids(a.begin(), a.end());
  for (auto &id : b)
    if (ids.count(id)) {
      common.insert(id);
      auto c = commit(r, id);
      older.insert(value(c, "parent"));
      older.insert(value(c, "second"));
    }
  for (auto &id : a)
    if (common.count(id) && !older.count(id))
      return id;
  throw std::runtime_error("no common ancestor");
}
bool combine(string base, string left, string right, string &out) {
  auto original = lines(base);
  auto changes = edits(original, lines(left));
  auto incoming = edits(original, lines(right));
  changes.insert(changes.end(), incoming.begin(), incoming.end());
  std::sort(changes.begin(), changes.end(), [](auto &a, auto &b) {
    return std::tie(a.begin, a.end) < std::tie(b.begin, b.end);
  });
  size_t cursor = 0;
  const Edit *previous = nullptr;
  for (auto &e : changes) {
    if (previous && previous->begin == e.begin && previous->end == e.end &&
        previous->insert == e.insert)
      continue;
    if (e.begin < cursor || (previous && previous->begin == e.begin))
      return false;
    while (cursor < e.begin)
      out += original[cursor++];
    for (auto &s : e.insert)
      out += s;
    cursor = e.end;
    previous = &e;
  }
  while (cursor < original.size())
    out += original[cursor++];
  return true;
}
Map reconcile(const Repo &r, const Map &base, const Map &ours,
              const Map &theirs, Map &conflicts) {
  Map result = ours;
  for (auto &k : keys(base, theirs)) {
    auto b = value(base, k), x = value(ours, k), y = value(theirs, k);
    if (y == b || x == y)
      continue;
    if (x == b) {
      if (y.empty())
        result.erase(k);
      else
        result[k] = y;
      continue;
    }
    auto content = [&](string id) {
      return id.empty() ? string{} : get(r, id, "blob");
    };
    auto left = content(x), right = content(y), original = content(b);
    string merged;
    bool text = !binary(left) && !binary(right) && !binary(original);
    if (text && !x.empty() && !y.empty() && !b.empty() &&
        combine(original, left, right, merged)) {
      result[k] = put(r, "blob", merged);
      continue;
    }
    if (text) {
      auto endLine = [](string s) {
        if (!s.empty() && s.back() != '\n')
          s += '\n';
        return s;
      };
      result[k] = put(r, "blob",
                      "<<<<<<< CURRENT\n" + endLine(left) + "=======\n" +
                          endLine(right) + ">>>>>>> INCOMING\n");
    }
    conflicts["!" + k] = y.empty() ? "deleted" : y;
  }
  return result;
}
void resolved(const Repo &r, string arg) {
  auto p = r.meta / "MERGE";
  if (!fs::exists(p))
    return;
  auto state = parse(read(p));
  auto index = indexOf(r);
  auto scope = scopeOf(r, arg);
  for (auto &item : parse(read(p)))
    if (item.first.front() == '!' && inside(item.first.substr(1), scope)) {
      auto k = item.first.substr(1);
      if (index.count(k) &&
          get(r, index.at(k), "blob").find("<<<<<<< CURRENT") != string::npos)
        continue;
      state.erase(item.first);
    }
  write(p, encode(state));
}
void merge(const Repo &r, string target) {
  auto p = r.meta / "MERGE";
  if (target == "--abort" || target == "--continue") {
    auto state = parse(read(p));
    require(head(r) == state.at("start"), "HEAD changed");
    if (target == "--abort")
      install(r, snapshot(r, head(r)));
    else {
      require(state.size() == 2, "resolve conflicts with vx add");
      commit(r, state.at("incoming"));
      save(r, "Merge " + state.at("incoming").substr(0, 12),
           state.at("incoming"));
    }
    fs::remove(p);
    return;
  }
  require(!fs::exists(p), "already merging");
  clean(r);
  auto start = head(r), incoming = read(ref(r, target));
  require(!incoming.empty(), "empty branch");
  auto base = start.empty() ? start : ancestor(r, start, incoming);
  if (base == incoming) {
    std::cout << "Already up to date\n";
    return;
  }
  if (base == start) {
    install(r, snapshot(r, incoming));
    write(current(r), incoming);
    std::cout << "Fast-forward\n";
    return;
  }
  Map state{{"start", start}, {"incoming", incoming}};
  auto result = reconcile(r, snapshot(r, base), snapshot(r, start),
                          snapshot(r, incoming), state);
  install(r, result);
  write(p, encode(state));
  if (state.size() > 2)
    throw std::runtime_error("merge conflicts, see vx status");
  merge(r, "--continue");
}
} // namespace vx
