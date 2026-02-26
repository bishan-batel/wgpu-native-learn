#pragma once
#include <crab/preamble.hpp>
#include <fmt/base.h>
#include <fmt/ostream.h>
#include "webgpu/webgpu.hpp"

template<>
struct fmt::formatter<wgpu::Instance> : fmt::ostream_formatter {};
