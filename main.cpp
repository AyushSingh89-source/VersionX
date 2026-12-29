#include "vx.hpp"
int main(int argc, char **argv) {
  try {
    vx::run({argv + 1, argv + argc});
  } catch (const std::exception &e) {
    std::cerr << "vx: " << e.what() << '\n';
    return 1;
  }
}
