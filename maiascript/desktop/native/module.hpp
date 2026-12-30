#pragma once
#include "runtime.hpp"

desktop::Image loadModule(const char *path);
desktop::Image parseModule(const std::vector<uint8_t> &file);
