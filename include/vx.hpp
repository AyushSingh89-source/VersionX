#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <vector>
namespace vx {
namespace fs = std::filesystem;
using std::string;
using Path = fs::path;
using List = std::vector<string>;
using Map = std::map<string, string>;
inline void require(bool ok, string why) {
  if (!ok)
    throw std::runtime_error(why);
}
string read(Path p);
void write(Path p, const string &data);
Map parse(string data);
string encode(const Map &m);
struct Repo {
  Path root, meta;
  Repo();
  void execute(List a);
};
void run(List a);
} // namespace vx
namespace vx {
string hashBytes(const string &);
bool validId(string);
void component(string);
Path objectPath(const Repo &, string);
string put(const Repo &, string, const string &);
string get(const Repo &, string, string);
string tree(const Repo &, const Map &);
Map flatten(const Repo &, string, int = 0);
} // namespace vx
namespace vx {
string value(const Map &, string);
std::set<string> keys(const Map &, const Map &);
Path safe(const Repo &, string);
Map indexOf(const Repo &);
string branch(const Repo &);
Path current(const Repo &);
string head(const Repo &);
Map commit(const Repo &, string);
Map snapshot(const Repo &, string);
void save(const Repo &, string, string = "");
inline bool inside(string key, string scope) {
  return scope.empty() || scope == key || key.rfind(scope + "/", 0) == 0;
}
Map working(const Repo &, const Map &, bool = false, string = "");
string scopeOf(const Repo &, string);
void stagePaths(const Repo &, string, bool);
void status(const Repo &);
} // namespace vx
namespace vx {
Path ref(const Repo &, string);
string resolve(const Repo &, string);
List history(const Repo &, string);
void display(const Repo &, string, string);
void clean(const Repo &);
void install(const Repo &, const Map &, bool cleanCheckout = false);
void branches(const Repo &, List);
} // namespace vx
namespace vx {
struct Edit {
  size_t begin, end;
  List insert;
};
using Edits = std::vector<Edit>;
List lines(const string &);
bool binary(const string &);
Edits edits(const List &, const List &);
void diff(const Repo &, List);
} // namespace vx
namespace vx {
void merge(const Repo &, string);
void resolved(const Repo &, string);
Map reconcile(const Repo &, const Map &, const Map &, const Map &, Map &);
} // namespace vx
namespace vx {
void undo(const Repo &, List);
}
namespace vx {
void tags(const Repo &, List);
void inspect(const Repo &, List);
void stash(const Repo &, List);
} // namespace vx
