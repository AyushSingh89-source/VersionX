#include "vx.hpp"
namespace vx {
Path ref(const Repo &r, string name) {
  component(name);
  require(name[0] != '-' && name != "HEAD" &&
              name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNO"
                                     "PQRSTUVWXYZ0123456789._-") ==
                  string::npos,
          "invalid branch");
  return r.meta / "refs/heads" / name;
}
string resolve(const Repo &r, string prefix) {
  if (prefix == "HEAD")
    return head(r);
  auto p = ref(r, prefix);
  if (fs::exists(p))
    return read(p);
  auto tag = r.meta / "refs/tags" / prefix;
  if (fs::exists(tag))
    return read(tag);
  require(prefix.size() >= 4 && prefix.size() <= 64,
          "use at least four hex digits");
  if (validId(prefix)) {
    commit(r, prefix);
    return prefix;
  }
  string result;
  auto dir = r.meta / "objects" / prefix.substr(0, 2);
  require(prefix.find_first_not_of("0123456789abcdef") == string::npos &&
              fs::is_directory(dir),
          "unknown commit");
  for (auto &item : fs::directory_iterator(dir)) {
    auto id = prefix.substr(0, 2) + item.path().filename().string();
    if (id.rfind(prefix, 0) == 0 && validId(id) &&
        read(item.path()).rfind("commit ", 0) == 0) {
      require(result.empty(), "ambiguous commit");
      result = id;
    }
  }
  require(!result.empty(), "unknown commit");
  commit(r, result);
  return result;
}
List history(const Repo &r, string start) {
  List queue;
  if (!start.empty())
    queue.push_back(start);
  std::set<string> seen{start};
  for (size_t i = 0; i < queue.size(); ++i) {
    auto data = commit(r, queue[i]);
    for (auto k : {"parent", "second"})
      if (data.count(k) && seen.insert(data[k]).second)
        queue.push_back(data[k]);
  }
  return queue;
}
void display(const Repo &r, string id, string mode) {
  auto data = commit(r, id);
  bool shortForm = mode == "--oneline";
  if (mode == "--graph")
    std::cout << "* ";
  std::cout << (shortForm ? id.substr(0, 12) : id) << " " << data.at("message")
            << "\n";
  if (!shortForm)
    std::cout << "  " << data.at("author") << "  Unix time " << data.at("time")
              << "\n";
  if (mode == "--graph")
    for (auto k : {"parent", "second"})
      if (data.count(k))
        std::cout << (string(k) == "parent" ? "  |-> " : "  \\-> ")
                  << data[k].substr(0, 12) << "\n";
}
void clean(const Repo &r) {
  auto index = indexOf(r);
  require(snapshot(r, head(r)) == index, "staged changes");
  auto disk = working(r, index);
  for (auto &[k, id] : index)
    require(value(disk, k) == id, "local change: " + k);
}
void install(const Repo &r, const Map &next, bool cleanCheckout) {
  auto old = indexOf(r);
  std::set<string> names;
  for (auto &[k, id] : next) {
    auto p = safe(r, k);
    // Reject structural changes before touching the first working file.
    for (auto parent = p.parent_path(); parent != r.root;
         parent = parent.parent_path())
      require(!fs::exists(parent) || fs::is_directory(parent),
              "parent is a file");
    string lower = k;
    for (auto &c : lower)
      c = char(std::tolower((unsigned char)c));
    require(names.insert(lower).second, "case collision");
    require(!fs::exists(p) || (old.count(k) && fs::is_regular_file(p)),
            "would overwrite " + k);
    require(!fs::exists(p.string() + ".vx-tmp"), "occupied temporary path");
    get(r, id, "blob");
  }
  for (auto &[k, id] : old)
    if (!next.count(k)) {
      auto p = safe(r, k);
      require(!fs::exists(p) || fs::is_regular_file(p), "unsafe removal");
    }
  for (auto &[k, id] : next)
    if (!cleanCheckout || value(old, k) != id)
      write(safe(r, k), get(r, id, "blob"));
  for (auto &[k, id] : old)
    if (!next.count(k))
      fs::remove(safe(r, k));
  write(r.meta / "index", encode(next));
}
void branches(const Repo &r, List a) {
  if (a.size() == 1 && a[0] == "branch") {
    for (auto &item : fs::directory_iterator(r.meta / "refs/heads")) {
      auto name = item.path().filename().string();
      std::cout << (name == branch(r) ? "* " : "  ") << name << "\n";
    }
    return;
  }
  bool checkout = a[0] == "checkout";
  require(a.size() == 2 || (a.size() == 3 && a[1] == (checkout ? "-b" : "-d")),
          "invalid branch arguments");
  auto name = a.back();
  auto p = ref(r, name);
  if (!checkout && a.size() == 3) {
    require(!fs::equivalent(p, current(r)), "current branch");
    require(fs::remove(p), "unknown branch");
    return;
  }
  if (checkout)
    clean(r);
  if (!checkout || a.size() == 3) {
    require(!fs::exists(p), "branch exists");
    write(p, head(r));
  }
  if (checkout) {
    install(r, snapshot(r, read(p)), true);
    write(r.meta / "HEAD", "refs/heads/" + name);
  }
}
} // namespace vx
