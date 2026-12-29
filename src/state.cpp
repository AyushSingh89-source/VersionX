#include "vx.hpp"
#include <ctime>
namespace vx {
string value(const Map &m, string key) {
  auto it = m.find(key);
  return it == m.end() ? "" : it->second;
}
std::set<string> keys(const Map &a, const Map &b) {
  std::set<string> result;
  for (auto m : {&a, &b})
    for (auto &item : *m)
      result.insert(item.first);
  return result;
}
Path safe(const Repo &r, string key) {
  require(std::count(key.begin(), key.end(), '/') < 128, "path too deep");
  Path p = r.root;
  std::istringstream in(key);
  string name;
  require(!key.empty() && key.back() != '/', "invalid path");
  while (std::getline(in, name, '/')) {
    component(name);
    p /= name;
    require(!fs::is_symlink(p), "symlink refused");
  }
  return p;
}
Map indexOf(const Repo &r) {
  auto m = parse(read(r.meta / "index"));
  for (auto &[k, id] : m) {
    safe(r, k);
    require(validId(id), "bad index");
  }
  return m;
}
string branch(const Repo &r) {
  auto ref = read(r.meta / "HEAD");
  require(ref.rfind("refs/heads/", 0) == 0, "bad HEAD");
  component(ref.substr(11));
  return ref.substr(11);
}
Path current(const Repo &r) { return r.meta / "refs/heads" / branch(r); }
string head(const Repo &r) {
  auto id = read(current(r));
  require(id.empty() || validId(id), "bad ref");
  return id;
}
Map commit(const Repo &r, string id) {
  auto m = parse(get(r, id, "commit"));
  require(validId(m.at("tree")) && !m.at("author").empty() &&
              !m.at("message").empty() && !m.at("time").empty(),
          "invalid commit");
  for (auto key : {"parent", "second"})
    if (m.count(key))
      require(validId(m.at(key)), "invalid parent");
  return m;
}
Map snapshot(const Repo &r, string id) {
  return id.empty() ? Map{} : flatten(r, commit(r, id).at("tree"));
}
void save(const Repo &r, string message, string second) {
  auto config = parse(read(r.meta / "config"));
  require(!config["user.name"].empty() && !config["user.email"].empty(),
          "configure user.name and user.email");
  require(!message.empty() && message.find_first_of("\r\n\t") == string::npos,
          "expected single-line message");
  auto parent = head(r);
  auto index = indexOf(r);
  require(!second.empty() || snapshot(r, parent) != index, "nothing staged");
  for (auto &item : index)
    get(r, item.second, "blob");
  Map data{{"tree", tree(r, index)},
           {"message", message},
           {"author", config["user.name"] + " <" + config["user.email"] + ">"},
           {"time", std::to_string(std::time(nullptr))}};
  if (!parent.empty())
    data["parent"] = parent;
  if (!second.empty())
    data["second"] = second;
  auto id = put(r, "commit", encode(data));
  write(current(r), id);
  std::cout << id << " " << message << "\n";
}
bool matches(string pattern, string name) {
  size_t i = 0, j = 0, star = string::npos, retry = 0;
  while (j < name.size()) {
    if (i < pattern.size() && pattern[i] == '*') {
      star = i++;
      retry = j;
    } else if (i < pattern.size() &&
               (pattern[i] == '?' || pattern[i] == name[j])) {
      ++i;
      ++j;
    } else if (star != string::npos) {
      i = star + 1;
      j = ++retry;
    } else
      return false;
  }
  while (i < pattern.size() && pattern[i] == '*')
    ++i;
  return i == pattern.size();
}
Map working(const Repo &r, const Map &index, bool stage, string scope) {
  Map files;
  List patterns;
  if (fs::exists(r.root / ".vxignore")) {
    std::istringstream in(read(r.root / ".vxignore"));
    string pat;
    while (std::getline(in, pat)) {
      if (!pat.empty() && pat.back() == '\r')
        pat.pop_back();
      if (!pat.empty() && pat[0] != '#')
        patterns.push_back(pat);
    }
  }
  for (auto it = fs::recursive_directory_iterator(r.root);
       it != fs::recursive_directory_iterator(); ++it) {
    auto path = it->path();
    auto k = path.lexically_relative(r.root).generic_string();
    if (path.filename() == ".versionx" || it->is_symlink()) {
      it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file() || !inside(k, scope))
      continue;
    bool ignore = false;
    if (!index.count(k))
      for (auto &pat : patterns)
        if (matches(pat, k) || matches(pat, path.filename().string()) ||
            (pat.back() == '/' && k.rfind(pat, 0) == 0))
          ignore = true;
    if (ignore)
      continue;
    safe(r, k);
    if (!stage && !index.count(k)) {
      files[k] = "untracked";
      continue;
    }
    auto bytes = read(path);
    files[k] =
        stage
            ? put(r, "blob", bytes)
            : hashBytes("blob " + std::to_string(bytes.size()) + "\n" + bytes);
  }
  return files;
}
string scopeOf(const Repo &r, string arg) {
  require(!arg.empty(), "empty path");
  auto s = fs::absolute(arg)
               .lexically_normal()
               .lexically_relative(r.root)
               .generic_string();
  require(!s.empty(), "outside repository");
  if (s == ".")
    return "";
  if (s.back() == '/')
    s.pop_back();
  safe(r, s);
  return s;
}
void stagePaths(const Repo &r, string arg, bool undo) {
  auto scope = scopeOf(r, arg);
  auto index = indexOf(r);
  auto source = undo ? snapshot(r, head(r)) : working(r, index, true, scope);
  bool found = false;
  Map pending;
  bool merging = fs::exists(r.meta / "MERGE");
  if (merging)
    pending = parse(read(r.meta / "MERGE"));
  for (auto &key : keys(index, source))
    if (inside(key, scope) && (!merging || pending.count("!" + key))) {
      found = true;
      if (source.count(key))
        index[key] = source.at(key);
      else
        index.erase(key);
    }
  require(found || scope.empty() || (merging && pending.count("!" + scope)),
          "no matching files");
  write(r.meta / "index", encode(index));
}
void status(const Repo &r) {
  auto index = indexOf(r), base = snapshot(r, head(r)),
       disk = working(r, index);
  std::cout << "On branch " << branch(r) << "\n";
  bool clean = !fs::exists(r.meta / "MERGE");
  auto report = [&](const Map &a, const Map &b, bool staged) {
    for (auto &key : keys(a, b))
      if (value(a, key) != value(b, key)) {
        clean = false;
        std::cout << (staged ? "staged " : "")
                  << (!a.count(key)   ? (staged ? "added " : "untracked ")
                      : !b.count(key) ? "deleted "
                                      : "modified ")
                  << key << "\n";
      }
  };
  report(base, index, true);
  report(index, disk, false);
  if (clean)
    std::cout << "Working directory clean\n";
}
} // namespace vx
