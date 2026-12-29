#include "vx.hpp"
#include <chrono>
#include <random>
using namespace vx;
using Clock = std::chrono::steady_clock;
template <class F> double measure(F fn) {
  auto start = Clock::now();
  fn();
  return std::chrono::duration<double, std::milli>(Clock::now() - start)
      .count();
}
int main() {
  std::cerr << "files,init_ms,add_ms,commit_ms,lookup100_ms,diff_ms,checkout_"
               "ms,logical_bytes,unique_payload_bytes\n";
  for (int n : {100, 1000, 10000}) {
    auto old = fs::current_path(),
         dir = fs::temp_directory_path() /
               ("vxbench-" + std::to_string(std::random_device{}()));
    require(fs::create_directory(dir), "temp collision");
    fs::current_path(dir);
    double init = measure([] { run({"init"}); });
    run({"config", "user.name", "Benchmark"});
    run({"config", "user.email", "test@example.com"});
    for (int i = 0; i < n; ++i)
      write(dir / std::to_string(i), string(1023, char('A' + i % 10)) + "\n");
    double add = measure([] { run({"add", "."}); });
    double commitTime = measure([] { run({"commit", "-m", "base"}); });
    Repo r;
    auto index = indexOf(r);
    std::set<string> ids;
    for (auto &item : index)
      ids.insert(item.second);
    double lookup = measure([&] {
      for (int i = 0; i < 100; ++i)
        get(r, index.at(std::to_string(i)), "blob");
    });
    run({"checkout", "-b", "change"});
    write(dir / "0", "changed\n");
    double diffTime = measure([] { run({"diff"}); });
    run({"add", "0"});
    run({"commit", "-m", "changed"});
    double checkout = measure([] { run({"checkout", "main"}); });
    std::cerr << n << "," << init << "," << add << "," << commitTime << ","
              << lookup << "," << diffTime << "," << checkout << "," << n * 1024
              << "," << ids.size() * 1024 << "\n";
    fs::current_path(old);
    fs::remove_all(dir);
  }
}
