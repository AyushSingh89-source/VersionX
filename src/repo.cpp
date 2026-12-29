#include "vx.hpp"
namespace vx {
string read(Path p) {
  require(fs::is_regular_file(p) && !fs::is_symlink(p) &&
              fs::file_size(p) <= 134217728,
          "missing, unsafe or oversized: " + p.string());
  std::ifstream in(p, std::ios::binary);
  in.exceptions(std::ios::badbit | std::ios::failbit);
  string data(fs::file_size(p), 0);
  in.read(data.data(), data.size());
  return data;
}
void write(Path p, const string &data) {
  fs::create_directories(p.parent_path());
  Path tmp = p;
  tmp += ".vx-tmp";
  require(fs::symlink_status(tmp).type() == fs::file_type::not_found,
          "temporary path occupied: " + tmp.string());
  std::ofstream out;
  out.exceptions(std::ios::badbit | std::ios::failbit);
  out.open(tmp, std::ios::binary);
  out << data;
  out.close();
  fs::rename(tmp, p);
}
Map parse(string data) {
  Map m;
  std::istringstream in(data);
  string line;
  while (std::getline(in, line)) {
    auto i = line.find('\t');
    require(i != string::npos && i &&
                m.emplace(line.substr(0, i), line.substr(i + 1)).second,
            "invalid record");
  }
  return m;
}
string encode(const Map &m) {
  string data;
  for (auto &[k, v] : m)
    data += k + "\t" + v + "\n";
  return data;
}
Repo::Repo() {
  root = fs::current_path();
  while (!fs::exists(root / ".versionx")) {
    require(root != root.root_path(), "outside a VersionX repository");
    root = root.parent_path();
  }
  meta = root / ".versionx";
  require(!fs::is_symlink(meta), "unsafe metadata");
}
struct Lock {
  Path path;
  explicit Lock(Path p) : path(p) {
    require(fs::create_directory(p), "repository locked");
  }
  ~Lock() {
    std::error_code ec;
    fs::remove(path, ec);
  }
};
void run(List a) {
  if (a == List{"--version"}) {
    std::cout << "VersionX 0.1.0\n";
    return;
  }
  if (a == List{"--help"}) {
    std::cout << R"(VersionX 0.1.0   Usage: vx COMMAND
  init                       Create a repository
  config --list | config user.name|user.email VALUE
  add PATH | status | commit -m MESSAGE
  restore --staged PATH | restore PATH [--force]
  log [--graph|--oneline] | show REV
  branch [NAME|-d NAME] | checkout [-b] NAME
  diff [--staged|REV REV]
  merge BRANCH | merge --abort | merge --continue
  reset --soft|--mixed|--hard REV [--force] | revert REV
  tag [NAME [REV]] | stash [save|list|apply|pop]
  fsck | gc [--dry-run]
REV accepts HEAD, a branch, a tag or a unique hash prefix (4+ hex).
)";
    return;
  }
  if (a == List{"init"}) {
    auto meta = fs::current_path() / ".versionx";
    require(fs::symlink_status(meta).type() == fs::file_type::not_found,
            "already initialized");
    Path tmp = meta;
    tmp += ".init";
    require(fs::create_directory(tmp), "initialization in progress");
    for (auto dir : {"objects", "refs/heads", "logs"})
      fs::create_directories(tmp / dir);
    for (auto file : {"config", "index", "refs/heads/main"})
      write(tmp / file, "");
    write(tmp / "HEAD", "refs/heads/main");
    fs::rename(tmp, meta);
    std::cout << "Initialized " << meta << "\n";
    return;
  }
  Repo repo;
  for (auto path : {"refs", "refs/heads", "refs/tags", "objects", "logs"})
    require(!fs::is_symlink(repo.meta / path), "unsafe metadata");
  Lock lock(repo.meta / "lock");
  repo.execute(a);
}
void Repo::execute(List a) {
  require(!a.empty(), "see vx --help");
  if (fs::exists(meta / "MERGE")) {
    if (a[0] == "status")
      for (auto &item : parse(read(meta / "MERGE")))
        if (item.first[0] == '!')
          std::cout << "Conflict " << item.first.substr(1) << " incoming "
                    << item.second << "\n";
    require(a[0] != "commit" && a[0] != "checkout" && a[0] != "restore" &&
                a[0] != "reset" && a[0] != "revert" && a[0] != "stash",
            "merge active");
  }
  if (a[0] == "config") {
    auto p = meta / "config";
    auto m = parse(read(p));
    if (a == List{"config", "--list"}) {
      for (auto &[k, v] : m)
        std::cout << k << "=" << v << "\n";
      return;
    }
    require(a.size() == 3 && (a[1] == "user.name" || a[1] == "user.email") &&
                a[2].find_first_not_of(' ') != string::npos &&
                a[2].find_first_of("\t\r\n") == string::npos,
            "invalid configuration");
    if (a[1] == "user.email")
      require(a[2].find('@') == a[2].rfind('@') && a[2].find('@') > 0 &&
                  a[2].find('@') < a[2].size() - 1 &&
                  a[2].find(' ') == string::npos,
              "invalid email");
    m[a[1]] = a[2];
    write(p, encode(m));
    return;
  }
  if (a.size() == 2 && a[0] == "add") {
    stagePaths(*this, a[1], false);
    return resolved(*this, a[1]);
  }
  if (a.size() == 3 && a[0] == "restore" && a[1] == "--staged")
    return stagePaths(*this, a[2], true);
  if (a == List{"status"})
    return status(*this);
  if (a.size() == 3 && a[0] == "commit" && a[1] == "-m")
    return save(*this, a[2]);
  if (a[0] == "branch" || a[0] == "checkout")
    return branches(*this, a);
  if (a == List{"log"} || a == List{"log", "--graph"} ||
      a == List{"log", "--oneline"}) {
    for (auto &id : history(*this, head(*this)))
      display(*this, id, a.back());
    return;
  }
  if (a[0] == "diff" || (a[0] == "show" && a.size() == 2))
    return diff(*this, a);
  if (a.size() == 2 && a[0] == "merge")
    return merge(*this, a[1]);
  if (a[0] == "reset" || a[0] == "revert" || a[0] == "restore")
    return undo(*this, a);
  if (a[0] == "tag")
    return tags(*this, a);
  if (a[0] == "stash")
    return stash(*this, a);
  if (a == List{"fsck"} || a == List{"gc"} || a == List{"gc", "--dry-run"})
    return inspect(*this, a);
  throw std::runtime_error("invalid arguments, see vx --help");
}
} // namespace vx
