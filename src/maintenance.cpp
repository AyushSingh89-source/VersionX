#include "vx.hpp"
#include <chrono>
namespace vx {
void stash(const Repo &r, List args) {
  auto p = r.meta / "stashes";
  auto stack = fs::exists(p) ? parse(read(p)) : Map{};
  if (args == List{"stash", "list"}) {
    for (auto &item : stack)
      std::cout << item.first << " " << item.second << "\n";
    return;
  }
  if (args.size() == 1 || args == List{"stash", "save"}) {
    auto base = head(r);
    require(!base.empty(), "commit before stashing");
    auto index = indexOf(r), original = snapshot(r, base),
         disk = working(r, index);
    for (auto it = disk.begin(); it != disk.end();)
      if (!index.count(it->first))
        it = disk.erase(it);
      else {
        it->second = put(r, "blob", read(safe(r, it->first)));
        ++it;
      }
    require(index != original || disk != index, "nothing to stash");
    stack[std::to_string(stack.size())] = base + tree(r, index) + tree(r, disk);
    write(p, encode(stack));
    install(r, original);
    return;
  }
  require(args == List{"stash", "apply"} || args == List{"stash", "pop"},
          "invalid stash command");
  clean(r);
  require(!stack.empty(), "empty stash");
  auto key = std::to_string(stack.size() - 1);
  auto entry = stack.at(key);
  require(entry.substr(0, 64) == head(r),
          "stash base differs, return to original revision");
  auto index = flatten(r, entry.substr(64, 64)),
       disk = flatten(r, entry.substr(128));
  auto indexOfCached = indexOf(r);
  for (auto &item : index)
    if (!indexOfCached.count(item.first))
      require(!fs::exists(safe(r, item.first)),
              "stash conflicts with untracked file");
  install(r, disk);
  write(r.meta / "index", encode(index));
  if (args.back() == "pop") {
    stack.erase(key);
    write(p, encode(stack));
  }
}
void inspect(const Repo &r, List args) {
  Map kinds;
  std::map<string, Map> edges;
  Map roots;
  auto root = [&](string id, string type) {
    require(validId(id), "invalid root");
    roots[id] = type;
  };
  head(r);
  for (auto group : {"heads", "tags"}) {
    auto dir = r.meta / "refs" / group;
    if (!fs::exists(dir))
      continue;
    for (auto &file : fs::directory_iterator(dir)) {
      ref(r, file.path().filename().string());
      auto id = read(file.path());
      if (!id.empty() || string(group) == "tags")
        root(id, "commit");
    }
  }
  for (auto &item : indexOf(r))
    root(item.second, "blob");
  if (fs::exists(r.meta / "MERGE")) {
    auto data = parse(read(r.meta / "MERGE"));
    for (auto key : {"start", "incoming"})
      root(data.at(key), "commit");
  }
  if (fs::exists(r.meta / "stashes"))
    for (auto &item : parse(read(r.meta / "stashes"))) {
      auto s = item.second;
      root(s.substr(0, 64), "commit");
      root(s.substr(64, 64), "tree");
      root(s.substr(128), "tree");
    }
  for (auto &item : fs::recursive_directory_iterator(r.meta / "objects")) {
    require(!item.is_symlink(), "unsafe object");
    if (item.is_directory())
      continue;
    auto p = item.path();
    auto id = p.parent_path().filename().string() + p.filename().string();
    require(objectPath(r, id) == p, "invalid storage layout");
    auto raw = read(p);
    auto kind = raw.substr(0, raw.find(' '));
    auto body = get(r, id, kind);
    kinds[id] = kind;
    if (kind == "tree") {
      auto m = parse(body);
      require(encode(m) == body, "invalid tree encoding");
      for (auto &[name, v] : m) {
        component(name);
        require(v.size() == 65 && (v[0] == 't' || v[0] == 'b'), "bad tree");
        edges[id][v.substr(1)] = v[0] == 't' ? "tree" : "blob";
      }
    } else if (kind == "commit") {
      auto c = commit(r, id);
      edges[id][c.at("tree")] = "tree";
      for (auto key : {"parent", "second"})
        if (c.count(key))
          edges[id][c.at(key)] = "commit";
    } else
      require(kind == "blob", "unknown object");
  }
  for (auto &node : edges)
    for (auto &[id, type] : node.second)
      require(value(kinds, id) == type, "broken link: " + id);
  List queue;
  std::set<string> live;
  for (auto &[id, type] : roots) {
    require(value(kinds, id) == type, "broken root: " + id);
    queue.push_back(id);
  }
  for (size_t i = 0; i < queue.size(); ++i)
    if (live.insert(queue[i]).second)
      for (auto &item : edges[queue[i]])
        queue.push_back(item.first);
  std::cout << kinds.size() << " objects verified, " << live.size()
            << " reachable\n";
  if (args[0] == "gc") {
    require(fs::is_empty(r.meta / "logs"), "unknown log roots, refusing gc");
    using Clock = fs::file_time_type::clock;
    auto cutoff = Clock::now() - std::chrono::hours(24 * 30);
    // Keep dependencies of young objects too, so retained commits remain
    // readable.
    for (auto &item : kinds)
      if (fs::last_write_time(objectPath(r, item.first)) >= cutoff)
        queue.push_back(item.first);
    for (size_t i = 0; i < queue.size(); ++i)
      if (live.insert(queue[i]).second)
        for (auto &item : edges[queue[i]])
          queue.push_back(item.first);
    for (auto &item : kinds)
      if (!live.count(item.first)) {
        auto p = objectPath(r, item.first);
        std::cout << (args.size() == 1 ? "Removing " : "Would remove ")
                  << item.first << "\n";
        if (args.size() == 1)
          fs::remove(p);
      }
  }
}
void tags(const Repo &r, List args) {
  auto dir = r.meta / "refs/tags";
  fs::create_directories(dir);
  if (args.size() == 1) {
    for (auto &item : fs::directory_iterator(dir))
      std::cout << item.path().filename().string() << "\n";
    return;
  }
  require(args.size() <= 3, "invalid tag");
  auto p = dir / ref(r, args[1]).filename();
  require(!fs::exists(p), "tag exists");
  auto id = args.size() == 3 ? resolve(r, args[2]) : head(r);
  commit(r, id);
  write(p, id);
}
} // namespace vx
