#pragma once

#include <cstdint>
#include <vector>

namespace virex {
namespace mathx {

std::int64_t gcd(std::int64_t a, std::int64_t b);
std::int64_t lcm(std::int64_t a, std::int64_t b, bool& overflow);
bool factorial(std::int64_t n, std::int64_t& out);
bool is_prime(std::int64_t n);
bool next_prime(std::int64_t n, std::int64_t& out);

double mean(const std::vector<double>& values);
double median(std::vector<double> values);
double variance(const std::vector<double>& values);
double stddev(const std::vector<double>& values);

} // namespace mathx
} // namespace virex
