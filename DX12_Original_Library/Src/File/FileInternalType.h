#pragma once

// ファイル操作の内部型を定義する

// CSVの現在のフィールドをどの状態で読んでいるか
enum class CSVFieldState
{
	Unquoted, // 引用符で囲まれていない通常状態
	Quoted, // "..."の内側
	QuoteClosed // 閉じる引用符を読んだ直後
};
