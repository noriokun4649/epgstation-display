#pragma once
// 0を「記録なし」とする変数に入れる時刻。0にならず、渡した時刻より先にもならない値
#include <cstdint>

inline uint32_t stamp(uint32_t ms) { return (ms - 1) | 1; }
