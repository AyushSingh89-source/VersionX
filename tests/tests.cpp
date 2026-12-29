#include "vx.hpp"
#include <gtest/gtest.h>
#include <random>
using namespace vx;
struct Sandbox : testing::Test {
  Path old = fs::current_path(),
       dir = fs::temp_directory_path() /
             ("vx-" + std::to_string(std::random_device{}()));
  void SetUp() override {
    ASSERT_TRUE(fs::create_directory(dir));
    fs::current_path(dir);
    run({"init"});
  }
  void TearDown() override {
    fs::current_path(old);
    if (HasFatalFailure())
      return;
    fs::remove_all(dir);
  }
};
TEST_F(Sandbox, Init) {
  EXPECT_ANY_THROW(run({"init"}));
  fs::create_directory("sub");
  fs::current_path("sub");
  run({"config", "user.name", "Test User"});
  EXPECT_EQ(read("../.versionx/config"), "user.name\tTest User\n");
  EXPECT_ANY_THROW(run({"config", "user.email", "bad"}));
  fs::create_directory("../.versionx/lock");
  EXPECT_ANY_THROW(run({"config", "--list"}));
}
TEST_F(Sandbox, Storage) {
  EXPECT_EQ(hashBytes("abc"),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  Repo r;
  string bytes("a\0b", 3);
  auto id = put(r, "blob", bytes);
  EXPECT_EQ(get(r, id, "blob"), bytes);
  EXPECT_EQ(put(r, "blob", bytes), id);
  Map files{{"a/b", id}, {"c", id}};
  EXPECT_EQ(flatten(r, tree(r, files)), files);
  write(objectPath(r, id), "wrong");
  EXPECT_ANY_THROW(get(r, id, "blob"));
}
void identify() {
  run({"config", "user.name", "Test"});
  run({"config", "user.email", "test@example.org"});
}
void record(string msg) {
  run({"add", "."});
  run({"commit", "-m", msg});
}
TEST_F(Sandbox, Stage) {
  Repo r;
  identify();
  write(dir / "src/a", "one");
  write(dir / ".vxignore", "*.tmp");
  write(dir / "x.tmp", "ignored");
  run({"add", "."});
  EXPECT_EQ(indexOf(r).size(), 2u);
  write(dir / "src/a", "two");
  run({"commit", "-m", "first"});
  EXPECT_EQ(get(r, snapshot(r, head(r)).at("src/a"), "blob"), "one");
  run({"status"});
  EXPECT_ANY_THROW(run({"add", "../outside"}));
  fs::remove("src/a");
  run({"add", "src"});
  EXPECT_FALSE(indexOf(r).count("src/a"));
  run({"restore", "--staged", "src/a"});
  EXPECT_FALSE(fs::exists("src/a"));
  run({"add", "src/a"});
  run({"commit", "-m", "removed"});
  EXPECT_ANY_THROW(run({"commit", "-m", "empty"}));
}
TEST_F(Sandbox, Branches) {
  Repo r;
  identify();
  write(dir / "a", "a");
  record("base");
  auto base = head(r);
  run({"checkout", "-b", "dev"});
  write(dir / "b", "b");
  record("child");
  EXPECT_EQ(history(r, head(r)).size(), 2u);
  EXPECT_EQ(resolve(r, base.substr(0, 12)), base);
  run({"log", "--graph"});
  write(dir / "a", "dirty");
  EXPECT_ANY_THROW(run({"checkout", "main"}));
  write(dir / "a", "a");
  run({"checkout", "main"});
  EXPECT_FALSE(fs::exists("b"));
  write(dir / "b", "local");
  EXPECT_ANY_THROW(run({"checkout", "dev"}));
  EXPECT_EQ(read("b"), "local");
  EXPECT_ANY_THROW(run({"branch", "-d", "main"}));
  EXPECT_ANY_THROW(run({"branch", "../bad"}));
}
TEST_F(Sandbox, Diff) {
  auto e = edits(lines("a\nb\nc"), lines("a\nx\nc"));
  ASSERT_EQ(e.size(), 1u);
  EXPECT_EQ(e[0].begin, 1u);
  EXPECT_EQ(e[0].end, 2u);
  EXPECT_EQ(e[0].insert, List{"x\n"});
  EXPECT_TRUE(binary(string(1, 0)));
  identify();
  write(dir / "a", "a");
  record("base");
  write(dir / "a", "b");
  run({"diff"});
  run({"show", "HEAD"});
  fs::remove("a");
  run({"add", "."});
  run({"diff", "--staged"});
}
TEST_F(Sandbox, Merge) {
  Repo r;
  identify();
  write(dir / "a", "a\nb\nc");
  record("base");
  run({"checkout", "-b", "dev"});
  write(dir / "a", "A\nb\nc");
  record("left");
  run({"checkout", "main"});
  write(dir / "a", "a\nb\nC");
  record("right");
  run({"merge", "dev"});
  EXPECT_EQ(read("a"), "A\nb\nC");
  EXPECT_TRUE(commit(r, head(r)).count("second"));
  run({"checkout", "dev"});
  run({"merge", "main"});
  EXPECT_EQ(read("a"), "A\nb\nC");
  write(dir / "a", "left");
  record("dev");
  run({"checkout", "main"});
  write(dir / "a", "right");
  record("main");
  EXPECT_ANY_THROW(run({"merge", "dev"}));
  EXPECT_ANY_THROW(run({"merge", "--continue"}));
  EXPECT_EQ(read("a").find("<<<<<<< CURRENT"), 0u);
  run({"merge", "--abort"});
  EXPECT_EQ(read("a"), "right");
  EXPECT_ANY_THROW(run({"merge", "dev"}));
  write(dir / "a", "resolved");
  run({"add", "a"});
  run({"merge", "--continue"});
  EXPECT_EQ(read("a"), "resolved");
}
TEST_F(Sandbox, Undo) {
  Repo r;
  identify();
  write(dir / "a", "one");
  record("first");
  auto first = head(r);
  write(dir / "a", "two");
  record("second");
  auto second = head(r);
  run({"revert", second});
  EXPECT_EQ(read("a"), "one");
  EXPECT_EQ(commit(r, head(r)).at("parent"), second);
  run({"reset", "--soft", second});
  EXPECT_EQ(indexOf(r), snapshot(r, first));
  EXPECT_ANY_THROW(run({"reset", "--mixed", second}));
  run({"reset", "--mixed", second, "--force"});
  EXPECT_EQ(read("a"), "one");
  EXPECT_ANY_THROW(run({"restore", "a"}));
  run({"restore", "a", "--force"});
  EXPECT_EQ(read("a"), "two");
  write(dir / "a", "dirty");
  EXPECT_ANY_THROW(run({"reset", "--hard", first}));
  run({"reset", "--hard", first, "--force"});
  EXPECT_EQ(read("a"), "one");
}
TEST_F(Sandbox, Maintenance) {
  Repo r;
  identify();
  write(dir / "a", "base");
  record("base");
  run({"tag", "v1"});
  write(dir / "a", "staged");
  run({"add", "a"});
  write(dir / "a", "disk");
  run({"stash"});
  EXPECT_EQ(read("a"), "base");
  run({"fsck"});
  run({"stash", "pop"});
  EXPECT_EQ(read("a"), "disk");
  EXPECT_EQ(get(r, indexOf(r).at("a"), "blob"), "staged");
  auto orphan = objectPath(r, put(r, "blob", "orphan"));
  fs::last_write_time(orphan, fs::file_time_type::clock::now() -
                                  std::chrono::hours(800));
  run({"gc", "--dry-run"});
  EXPECT_TRUE(fs::exists(orphan));
  run({"gc"});
  EXPECT_FALSE(fs::exists(orphan));
  run({"fsck"});
  write(r.meta / "index.vx-tmp", "busy");
  EXPECT_ANY_THROW(run({"add", "a"}));
  EXPECT_EQ(get(r, indexOf(r).at("a"), "blob"), "staged");
  fs::remove(objectPath(r, head(r)));
  EXPECT_ANY_THROW(run({"fsck"}));
}
TEST_F(Sandbox, BinaryConflict) {
  identify();
  write(dir / "f", string("a\0", 2));
  record("a");
  run({"checkout", "-b", "side"});
  write(dir / "f", string("b\0", 2));
  record("b");
  run({"checkout", "main"});
  write(dir / "f", string("c\0", 2));
  record("c");
  EXPECT_ANY_THROW(run({"merge", "side"}));
  EXPECT_EQ(read("f"), string("c\0", 2));
  write(dir / "new", "unrelated");
  run({"add", "."});
  run({"merge", "--abort"});
  EXPECT_EQ(read("new"), "unrelated");
}
TEST_F(Sandbox, CheckoutKeepsUnchanged) {
  identify();
  write(dir / "f", "unchanged");
  record("base");
  run({"branch", "topic"});
  auto stamp = fs::last_write_time("f");
  run({"checkout", "topic"});
  EXPECT_EQ(fs::last_write_time("f"), stamp);
}
TEST_F(Sandbox, Safety) {
  Repo r;
  EXPECT_ANY_THROW(safe(r, ".versionx/HEAD"));
  EXPECT_ANY_THROW(safe(r, "../escape"));
  EXPECT_ANY_THROW(safe(r, "NUL"));
  EXPECT_ANY_THROW(run({"config", "user.email", "a@@b"}));
  EXPECT_ANY_THROW(run({"checkout", "absent"}));
  std::error_code ec;
  fs::create_directory_symlink(r.meta, dir / "alias", ec);
  if (!ec) {
    EXPECT_ANY_THROW(safe(r, "alias/HEAD"));
  }
  write(r.meta / "refs/heads/broken", string(64, '0'));
  EXPECT_ANY_THROW(run({"fsck"}));
}
TEST_F(Sandbox, StashConflict) {
  identify();
  write(dir / "a", "one");
  record("base");
  write(dir / "a", "two");
  run({"stash"});
  write(dir / "a", "three");
  EXPECT_ANY_THROW(run({"stash", "pop"}));
  EXPECT_EQ(read("a"), "three");
}
TEST_F(Sandbox, LcsBoundaries) {
  EXPECT_TRUE(edits({}, {}).empty());
  EXPECT_EQ(edits({}, {"a", "b"})[0].insert.size(), 2u);
  EXPECT_EQ(edits({"a", "b"}, {})[0].end, 2u);
  EXPECT_ANY_THROW(edits(List(3000), List(3000)));
  EXPECT_NE(lines("a"), lines("a\n"));
}
