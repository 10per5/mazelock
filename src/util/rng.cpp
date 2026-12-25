#include "util/rng.hpp"

#include <random>

namespace util {

namespace {
std::mt19937 rng{std::random_device{}()};
}

int rand_int(int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng);
}

float rand_float(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(rng);
}

} // namespace util
