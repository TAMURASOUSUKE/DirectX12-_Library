#pragma once
#include <array>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "../Component/Transform.h"
#include "../Math/TSMath.h"

// 値の調整機能のマクロが中で使う型と部品 ユーザーが直接使う必要はない
// 使う時はParam.hのTS_CLASSとTS_PARAMなどのマクロ RegisterとUnregisterだけを書く

// 調整できる値の種類
enum class ParamValueKind
{
	Int, // int
	Long, // long
	Float, // float
	Double, // double
	Bool, // bool
	Char, // char
	String, // std::string
	Vector2, // Vector2
	Vector3, // Vector3
	Vector4, // Vector4
	Color, // Vector4を色として扱う
	Transform, // 位置と回転と拡縮
	Curve, // 時間から値を引くカーブ
	Enum, // enum
	Button, // 値ではなく押すと関数を呼ぶボタン
};

// 値の並び方
enum class ParamContainerKind
{
	Single, // 1つだけ
	Fixed, // 数が決まっている並び arrayと普通の配列
	Resizable, // 数を変えられる並び vector
};

// 値一つ分の情報 型ごとに違う操作は関数のアドレスで持つ
struct ParamEntry
{
	std::string name{}; // 変数の名前 ファイルの中の名前と欄の名前にも使う
	ParamValueKind kind{ ParamValueKind::Int }; // 値の種類 並びの時は中身の種類
	ParamContainerKind container{ ParamContainerKind::Single }; // 値の並び方
	float minValue{ 0.0f }; // 最小 hasRangeがtrueの時だけ使う
	float maxValue{ 0.0f }; // 最大 hasRangeがtrueの時だけ使う
	bool hasRange{ false }; // 最小と最大があるか
	std::vector<std::string> items{}; // enumの選択肢の名前 空なら数で出す

	std::size_t(*count)(const void* _owner) { nullptr }; // 並びの今の数を返す
	void* (*element)(void* _owner, std::size_t _index) { nullptr }; // 値の住所を返す 1つだけの時は番号を使わない
	void (*resize)(void* _owner, std::size_t _count) { nullptr }; // 並びの数を変える 変えられない並びはnullptr
	void (*copy)(void* _to, const void* _from) { nullptr }; // 同じクラスの別の個体へ値を写す ボタンはnullptr
	void (*reset)(void* _owner) { nullptr }; // コードに書いた最初の値へ戻す ボタンはnullptr
	int (*readEnum)(const void* _element) { nullptr }; // enumをintとして読む enumの時だけ入る
	void (*writeEnum)(void* _element, int _value) { nullptr }; // enumへintから書く enumの時だけ入る
	void (*press)(void* _owner) { nullptr }; // 押された時に呼ぶ関数 ボタンの時だけ入る
};

// クラス1つ分の値の表
struct ParamClassTable
{
	std::string className{}; // クラスの名前 種類の名前を省いた時に使う
	std::vector<ParamEntry> entries{}; // 値の情報 宣言した順
};

// マクロが中で呼ぶ部品 ユーザーが呼ぶ必要はない
namespace Param::Detail
{
	// 対応している型が継ぐ土台
	template <ParamValueKind Kind> struct SupportedKind
	{
		static constexpr bool isSupported{ true }; // 対応しているか
		static constexpr ParamValueKind kind{ Kind }; // 値の種類
	};

	// 型から値の種類を引く 特殊化の無い型はenumだけ対応になる
	template <typename T> struct ValueKindOf
	{
		static constexpr bool isSupported{ std::is_enum_v<T> }; // 対応しているか
		static constexpr ParamValueKind kind{ ParamValueKind::Enum }; // 値の種類
	};
	template <> struct ValueKindOf<int> : SupportedKind<ParamValueKind::Int> {};
	template <> struct ValueKindOf<long> : SupportedKind<ParamValueKind::Long> {};
	template <> struct ValueKindOf<float> : SupportedKind<ParamValueKind::Float> {};
	template <> struct ValueKindOf<double> : SupportedKind<ParamValueKind::Double> {};
	template <> struct ValueKindOf<bool> : SupportedKind<ParamValueKind::Bool> {};
	template <> struct ValueKindOf<char> : SupportedKind<ParamValueKind::Char> {};
	template <> struct ValueKindOf<std::string> : SupportedKind<ParamValueKind::String> {};
	template <> struct ValueKindOf<Vector2> : SupportedKind<ParamValueKind::Vector2> {};
	template <> struct ValueKindOf<Vector3> : SupportedKind<ParamValueKind::Vector3> {};
	template <> struct ValueKindOf<Vector4> : SupportedKind<ParamValueKind::Vector4> {};
	template <> struct ValueKindOf<Transform> : SupportedKind<ParamValueKind::Transform> {};
	template <> struct ValueKindOf<Curve> : SupportedKind<ParamValueKind::Curve> {};

	// 型から並び方と中身の型を引く
	template <typename T> struct ShapeOf
	{
		using Element = T;
		static constexpr ParamContainerKind container{ ParamContainerKind::Single }; // 値の並び方
	};
	template <typename E> struct ShapeOf<std::vector<E>>
	{
		using Element = E;
		static constexpr ParamContainerKind container{ ParamContainerKind::Resizable }; // 値の並び方
	};
	template <typename E, std::size_t N> struct ShapeOf<std::array<E, N>>
	{
		using Element = E;
		static constexpr ParamContainerKind container{ ParamContainerKind::Fixed }; // 値の並び方
	};
	template <typename E, std::size_t N> struct ShapeOf<E[N]>
	{
		using Element = E;
		static constexpr ParamContainerKind container{ ParamContainerKind::Fixed }; // 値の並び方
	};

	// クラスごとの表 最初に触った時に1回だけ作られる
	template <typename Owner> ParamClassTable& Table()
	{
		static ParamClassTable table{};
		return table;
	}

	// 値を写す 普通の配列は代入できないので1つずつ写す
	template <typename T> void AssignValue(T& _to, const T& _from)
	{
		if constexpr (std::is_array_v<T>)
		{
			for (std::size_t i{ 0 }; i < std::size(_to); i++)
			{
				_to[i] = _from[i];
			}
		}
		else _to = _from;
	}

	// enumをintとして読む
	template <typename E> int ReadEnum(const void* _element)
	{
		return static_cast<int>(*static_cast<const E*>(_element));
	}

	// enumへintから書く
	template <typename E> void WriteEnum(void* _element, int _value)
	{
		*static_cast<E*>(_element) = static_cast<E>(_value);
	}

	// 個体の中のアドレスを返す
	template <typename Owner, typename T, T Owner::* Member> void* ElementOf(void* _owner, [[maybe_unused]] std::size_t _index)
	{
		T& value{ static_cast<Owner*>(_owner)->*Member }; // void*から元の型に戻して内部メンバを取り出す
		if constexpr (ShapeOf<T>::container == ParamContainerKind::Single) return &value; // コンパイル時にその型が一つだけの型ならそのまま返す
		else return &value[_index]; // そうでなければ指定番号を返す
	}

	// 個体の中の値の数を返す 1つだけの時は1
	template <typename Owner, typename T, T Owner::* Member> std::size_t CountOf([[maybe_unused]] const void* _owner)
	{
		if constexpr (ShapeOf<T>::container == ParamContainerKind::Single) return 1;
		else return std::size(static_cast<const Owner*>(_owner)->*Member); // 配列等なのでその数を返す
	}

	// 個体の中の並びの数を変える vectorだけ
	template <typename Owner, typename T, T Owner::* Member> void ResizeOf(void* _owner, std::size_t _count)
	{
		(static_cast<Owner*>(_owner)->*Member).resize(_count);
	}

	// 同じクラスの別の個体へ値を写す
	template <typename Owner, typename T, T Owner::* Member> void CopyOf(void* _to, const void* _from)
	{
		AssignValue(static_cast<Owner*>(_to)->*Member, static_cast<const Owner*>(_from)->*Member);
	}

	// クラスの名前を表に入れる
	template <typename Owner> bool SetClassName(const char* _className)
	{
		Table<Owner>().className = _className;
		return true;
	}

	// どの種類の値にも共通する情報を作る
	template <typename Owner, typename T, T Owner::* Member> ParamEntry MakeEntry(const char* _name, void (*_reset)(void* _owner))
	{
		using Element = typename ShapeOf<T>::Element;
		static_assert(ValueKindOf<Element>::isSupported, "TS_PARAMが対応していない型です");
		static_assert(!std::is_same_v<T, std::vector<bool>>, "vector<bool>は中身の住所を取れないので使えません");

		ParamEntry entry{};
		entry.name = _name;
		entry.kind = ValueKindOf<Element>::kind;
		entry.container = ShapeOf<T>::container;
		entry.count = &CountOf<Owner, T, Member>;
		entry.element = &ElementOf<Owner, T, Member>;
		entry.copy = &CopyOf<Owner, T, Member>;
		entry.reset = _reset;
		if constexpr (ShapeOf<T>::container == ParamContainerKind::Resizable) entry.resize = &ResizeOf<Owner, T, Member>;
		if constexpr (std::is_enum_v<Element>)
		{
			entry.readEnum = &ReadEnum<Element>;
			entry.writeEnum = &WriteEnum<Element>;
		}
		return entry;
	}

	// 値を表に足す
	template <typename Owner, typename T, T Owner::* Member> bool AddEntry(const char* _name, void (*_reset)(void* _owner))
	{
		Table<Owner>().entries.push_back(MakeEntry<Owner, T, Member>(_name, _reset));
		return true;
	}

	// 最小と最大つきの値を表に足す
	template <typename Owner, typename T, T Owner::* Member> bool AddRangeEntry(const char* _name, void (*_reset)(void* _owner), float _min, float _max)
	{
		using Element = typename ShapeOf<T>::Element;
		static_assert(std::is_same_v<Element, int> || std::is_same_v<Element, float>, "TS_PARAM_RANGEはintとfloatだけに使えます");

		ParamEntry entry{ MakeEntry<Owner, T, Member>(_name, _reset) };
		entry.minValue = _min;
		entry.maxValue = _max;
		entry.hasRange = true;
		Table<Owner>().entries.push_back(std::move(entry));
		return true;
	}

	// 色を表に足す
	template <typename Owner, typename T, T Owner::* Member> bool AddColorEntry(const char* _name, void (*_reset)(void* _owner))
	{
		static_assert(std::is_same_v<typename ShapeOf<T>::Element, Vector4>, "TS_PARAM_COLORはVector4だけに使えます");

		ParamEntry entry{ MakeEntry<Owner, T, Member>(_name, _reset) };
		entry.kind = ParamValueKind::Color;
		Table<Owner>().entries.push_back(std::move(entry));
		return true;
	}

	// 選択肢の名前つきのenumを表に足す
	template <typename Owner, typename T, T Owner::* Member> bool AddEnumEntry(const char* _name, void (*_reset)(void* _owner), std::initializer_list<const char*> _items)
	{
		static_assert(std::is_enum_v<typename ShapeOf<T>::Element>, "TS_PARAM_ENUMはenumだけに使えます");

		ParamEntry entry{ MakeEntry<Owner, T, Member>(_name, _reset) };
		for (const char* item : _items)
		{
			entry.items.emplace_back(item);
		}
		Table<Owner>().entries.push_back(std::move(entry));
		return true;
	}

	// ボタンを表に足す
	template <typename Owner> bool AddButton(const char* _name, void (*_press)(void* _owner))
	{
		ParamEntry entry{};
		entry.name = _name;
		entry.kind = ParamValueKind::Button;
		entry.press = _press;
		Table<Owner>().entries.push_back(std::move(entry));
		return true;
	}
}
