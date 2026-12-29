#include "vx.hpp"
namespace vx {
void undo(const Repo &r, List a) {
  bool force = a.back() == "--force";
  if (force)
    a.pop_back();
  require(!a.empty(), "invalid arguments");
  auto index = indexOf(r);
  if (a[0] == "restore" && a.size() == 2) {
    auto k = scopeOf(r, a[1]);
    auto path = safe(r, k);
    require(index.count(k), "not staged or tracked");
    auto bytes = get(r, index.at(k), "blob");
    require(!fs::exists(path) || read(path) == bytes || force,
            "restore would discard edits, use --force");
    write(path, bytes);
    return;
  }
  if (a[0] == "reset" && a.size() == 3) {
    auto id = resolve(r, a[2]);
    require(!id.empty(), "empty revision");
    auto target = snapshot(r, id);
    if (a[1] == "--hard") {
      if (!force)
        clean(r);
      install(r, target);
    } else if (a[1] == "--mixed") {
      require(force || index == snapshot(r, head(r)),
              "staged changes, use --force");
      write(r.meta / "index", encode(target));
    } else
      require(a[1] == "--soft", "unknown reset mode");
    write(current(r), id);
    return;
  }
  if (a[0] == "revert" && a.size() == 2 && !force) {
    clean(r);
    auto id = resolve(r, a[1]);
    auto data = commit(r, id);
    require(!data.count("second"), "cannot revert merge");
    Map conflicts;
    auto next = reconcile(r, snapshot(r, id), index,
                          snapshot(r, value(data, "parent")), conflicts);
    require(conflicts.empty(), "revert conflict, no files changed");
    install(r, next);
    save(r, "Revert " + id.substr(0, 12));
    return;
  }
  throw std::runtime_error("invalid undo arguments");
}
} // namespace vx
