#pragma once
#include <cstdint>

// 経路探索の内部だけで使う定数を定義(ユーザーに公開しない)

constexpr int MAX_NAV_MESH_COUNT{ 32 }; // 登録できる歩ける面の上限
constexpr int MAX_NAV_PATH_COUNT{ 2048 }; // 1回の経路で通る多角形と曲がり角の上限
constexpr int MAX_NAV_SEARCH_NODE_COUNT{ 65535 }; // 1回の経路で調べる多角形の上限(Detourが扱える最大)
constexpr int MAX_NAV_COLUMN_COUNT{ 128 }; // 真下を調べる時に集める多角形の上限
constexpr int NAV_TILE_CELL_COUNT{ 256 }; // タイルの1辺のマスの数
constexpr int NAV_ID_BITS{ 22 }; // タイルの番号と多角形の番号に使えるビットの合計(Detourの32ビットの番号から世代の分を引いた残り)
constexpr std::uint16_t NAV_WALKABLE_FLAG{ 1 }; // 歩ける多角形に付ける印
constexpr std::uint32_t NAV_FILE_MAGIC{ 0x564E5354 }; // 保存した歩ける面の先頭に書く印(TSNV)
constexpr std::uint32_t NAV_FILE_VERSION{ 1 }; // 保存の形の番号(形を変えたら上げる)
