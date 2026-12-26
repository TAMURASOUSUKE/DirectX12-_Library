#pragma once

// ハンドルをまとめる、分解して任意のデータをとりだす関数を提供する
inline constexpr int INDEX_BITS{ 16 }; // bitpackのインデックス部分
inline constexpr int INDEX_MASK{ (1 << INDEX_BITS) - 1 }; // 下位16ビットのマスク
inline constexpr int GENERATION_BITS{ 15 }; // 世代に使えるbit数 符号bitまで使うとハンドルが負になり無効と見分けられないので 31bitからindexの16bitを引いた数
inline constexpr unsigned int GENERATION_MASK{ (1u << GENERATION_BITS) - 1u }; // 世代の上限のマスク

// レジストリ操作

/// <summary>
/// 合成する
/// </summary>
/// <param name="_index">インデックス値</param>
/// <param name="_gen">世代値</param>
/// <returns>int型につめられたハンドル</returns>
constexpr int Pack(int _index, int _generation)
{
	return (_generation << INDEX_BITS) | (_index & INDEX_MASK); // indexが16bitを超えたら0にする
}

/// <summary>
/// 世代を1つ進める 上限を超えたら0へ戻す
/// 戻さずに増やし続けると Packした時に符号bitへはみ出してハンドルが負になり まだ生きているのに無効と判定される
/// 0へ戻った後は 同じ番号を32768回使い回す前のハンドルと見分けられなくなる
/// </summary>
/// <param name="_generation">今の世代</param>
/// <returns>次の世代</returns>
constexpr unsigned int NextGeneration(unsigned int _generation)
{
	return (_generation + 1u) & GENERATION_MASK;
}

/// <summary>
/// Index値を取り出す
/// </summary>
/// <param name="_packed">Packされたハンドル</param>
/// <returns>Index値</returns>
constexpr int UnpackIndex(int _packed)
{
	return _packed & INDEX_MASK;
}

/// <summary>
/// 世代値を取り出す
/// </summary>
/// <param name="_packed">Packされたハンドル</param>
/// <returns>世代値</returns>
constexpr int UnpackGen(int _packed)
{
	return _packed >> INDEX_BITS;
}
