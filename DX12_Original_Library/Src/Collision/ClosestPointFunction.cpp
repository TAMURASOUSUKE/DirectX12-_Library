#include <algorithm>
#include <array.>
#include "../Math/MathConstant.h"
#include "ClosestPointFunction.h"

Vector3 ClosestPointFunction::ClosestPointOnSegment(const Vector3& point, const Vector3& start, const Vector3& end)
{
	// 始点から終点へ向かう線分の方向ベクトル
	const Vector3 direction{ end - start };
	// 線分の長さの二乗 退化判定と投影割合tの計算に使う
	const float lengthSquared{ direction.LengthSquared() };
	// 始点と終点がほぼ同じなら線分は点なので唯一の点である始点を返す
	if (lengthSquared <= Math::EPSILON * Math::EPSILON) return start;
	// 点を線分方向へ投影し最近点が始点から終点までの何割の位置か求める clampにより直線への投影位置が線分外なら始点または終点に制限する
	const float t{ std::clamp(Vector3::Dot(point - start, direction) / lengthSquared, 0.0f, 1.0f) };
	// 始点から線分方向へtの割合だけ進め線分上の最近点を復元する
	return start + direction * t;
}

SegmentPair ClosestPointFunction::ClosestSegmentPair(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d)
{
	// 1本目と2本目の方向ベクトル。
	const Vector3 u{ b - a };
	const Vector3 v{ d - c };
	// 2本目の始点cから1本目の始点aへ向かうベクトル。
	const Vector3 w{ a - c };

	// ほぼ平行な線分でも計算が崩れにくいよう、割合はdoubleで計算
	const auto dot = [](const Vector3& _lhs, const Vector3& _rhs)
		{
			return static_cast<double>(_lhs.x) * _rhs.x + static_cast<double>(_lhs.y) * _rhs.y + static_cast<double>(_lhs.z) * _rhs.z;
		};

	// 1本目の線分の長さの二乗
	const double uu{ dot(u, u) };

	// 2本の線分方向の内積
	const double uv{ dot(u, v) };

	// 2本目の線分の長さの二乗
	const double vv{ dot(v, v) };

	// 始点間ベクトルを1本目の方向へ投影するための内積
	const double uw{ dot(u, w) };

	// 始点間ベクトルを2本目の方向へ投影するための内積
	const double vw{ dot(v, w) };
	// 長さの二乗をゼロとみなす境界値。
	const double tiny{ static_cast<double>(Math::EPSILON) * Math::EPSILON };
	// 各線分上にある最近点の割合。0が始点、1が終点。
	double s{ 0.0 };
	double t{ 0.0 };

	// 両方の線分が点に潰れている場合、各始点がそのまま最近点になる。
	if (uu <= tiny && vv <= tiny) return { a, c };
	// 1本目だけが点なら、点aを2本目へ投影してtだけを求める。
	if (uu <= tiny) t = std::clamp(vw / vv, 0.0, 1.0);
	// 2本目だけが点なら、点cを1本目へ投影してsだけを求める。
	// wはa-cなので、aからcへの方向へ直すためuwに負号を付ける。
	else if (vv <= tiny) s = std::clamp(-uw / uu, 0.0, 1.0);
	else
	{
		// 2本の方向がどれだけ平行に近いかを表す値。
		// 非平行なら連立方程式から、1本目側の最近点割合sを求められる。
		const double denominator{ uu * vv - uv * uv };
		if (denominator > tiny) s = std::clamp((uv * vw - vv * uw) / denominator, 0.0, 1.0);

		// 求めたsに対して、2本目の直線上で最も近くなるtを求める。
		// 平行時はs=0のままなので、1本目の始点aに最も近いtから調べる。
		t = (uv * s + vw) / vv;

		// tが始点より外ならt=0に固定し、点cに最も近いsを求め直す。
		if (t < 0.0)
		{
			t = 0.0;
			s = std::clamp(-uw / uu, 0.0, 1.0);
		}
		// tが終点より外ならt=1に固定し、点dに最も近いsを求め直す。
		else if (t > 1.0)
		{
			t = 1.0;
			s = std::clamp((uv - uw) / uu, 0.0, 1.0);
		}
	}
	// 割合sとtから、各線分上の最近点を復元して返す。
	return { a + u * static_cast<float>(s), c + v * static_cast<float>(t) };
}

TriangleClosestPoint ClosestPointFunction::ClosestPointOnTriangle(const Vector3& _point, const Vector3& _a, const Vector3& _b, const Vector3& _c)
{
	// 逆方向は逆ベクトルで対応するためこの三つを基本的には使う
	const Vector3 AB{ _b - _a }; // A->B
	const Vector3 AC{ _c - _a }; // A->C
	const Vector3 BC{ _c - _b }; // B->C

	// 頂点の検査

	// 頂点A
	const Vector3 AP{ _point - _a }; // A->P
	const float APdotAB{ Vector3::Dot(AP, AB) };
	const float APdotAC{ Vector3::Dot(AP, AC) };
	// どちらの内積も負の値ならABACどちらの辺の逆ベクトル方向に交差した空間内にあるということなので頂点Aを最近点とする
	if (APdotAB <= 0 && APdotAC <= 0) return TriangleClosestPoint{ _a, TriangleRegion::VertexA };

	// 頂点B
	const Vector3 BP{ _point - _b }; // B->P
	const float BPdotBA{ Vector3::Dot(BP, -AB) };
	const float BPdotBC{ Vector3::Dot(BP, BC) };
	// どちらの内積も負の値ならBABCどちらの辺の逆ベクトル方向に交差した空間内にあるということなので頂点Bを最近点とする
	if (BPdotBA <= 0 && BPdotBC <= 0) return TriangleClosestPoint{ _b, TriangleRegion::VertexB };

	// 頂点C
	const Vector3 CP{ _point - _c }; // C->P
	const float CPdotCA{ Vector3::Dot(CP, -AC) };
	const float CPdotCB{ Vector3::Dot(CP, -BC) };
	// どちらの内積も負の値ならCACBどちらの辺の逆ベクトル方向に交差した空間内にあるということなので頂点Cを最近点とする
	if (CPdotCA <= 0 && CPdotCB <= 0) return TriangleClosestPoint{ _c, TriangleRegion::VertexC };

	// 辺のチェック
	const Vector3 n{ Vector3::Cross(AB, AC) }; // 法線
	// AB
	const Vector3 nCrossAB{ Vector3::Cross(n, AB) }; // 法線と調べる軸での外積で点が外側にあるか調べるベクトルを出す
	const float sideAB{ Vector3::Dot(nCrossAB, AP) }; // 調べる軸の内側か外側かを見る
	// 外側だったときはAB上に最近点があるとみるのでClosestPointOnSegmentで最近点を出す
	if (sideAB <= 0 && APdotAB >= 0 && BPdotBA >= 0) return TriangleClosestPoint{ ClosestPointOnSegment(_point, _a, _b), TriangleRegion::EdgeAB };

	// BC
	const Vector3 nCrossBC{ Vector3::Cross(n, BC) }; // 法線と調べる軸での外積で点が外側にあるか調べるベクトルを出す
	const float sideBC{ Vector3::Dot(nCrossBC, BP) }; // 調べる軸の内側か外側かを見る
	// 外側だったときはBC上に最近点があるとみるのでClosestPointOnSegmentで最近点を出す
	if (sideBC <= 0 && BPdotBC >= 0 && CPdotCB >= 0) return TriangleClosestPoint{ ClosestPointOnSegment(_point, _b, _c), TriangleRegion::EdgeBC };

	// CA
	const Vector3 nCrossCA{ Vector3::Cross(n, -AC) }; // 法線と調べる軸での外積で点が外側にあるか調べるベクトルを出す
	const float sideCA{ Vector3::Dot(nCrossCA, CP) }; // 調べる軸の内側か外側かを見る
	// 外側だったときはCA上に最近点があるとみるのでClosestPointOnSegmentで最近点を出す
	if (sideCA <= 0 && CPdotCA >= 0 && APdotAC >= 0) return TriangleClosestPoint{ ClosestPointOnSegment(_point, _c, _a), TriangleRegion::EdgeCA };

	// ここまで来たら面を探索する
	const float nLengthSqr{ n.LengthSquared() };
	const float k{ Vector3::Dot(AP, n) / nLengthSqr }; // n方向にAPを投影した長さがnの長さのうちどのくらいの割合を占めているか
	return TriangleClosestPoint{ _point - n * k, TriangleRegion::Face }; // 位置から高さだけ引いて面に引き込む
}

Vector3 ClosestPointFunction::ClosestPointOnSegmentToTriangle(const Vector3& _start, const Vector3& _end, const Triangle& _triangle)
{
	const Vector3& a{ _triangle.a };
	const Vector3& b{ _triangle.b };
	const Vector3& c{ _triangle.c };

	// 線分が三角形を貫いているなら交点が最近点(距離0)
	const Vector3 n{ Vector3::Cross(b - a, c - a) }; // 面の法線
	const float startSide{ Vector3::Dot(_start - a, n) }; // 始点が面のどちら側か
	const float endSide{ Vector3::Dot(_end - a, n) }; // 終点が面のどちら側か
	if (startSide * endSide < 0.0f)
	{
		// 符号が逆なら線分は面をまたいでいる startSideが0になる割合が面との交点
		const float t{ startSide / (startSide - endSide) };
		const Vector3 crossing{ _start + (_end - _start) * t };
		// 交点が三角形の中にあれば面の領域で返る
		if (ClosestPointOnTriangle(crossing, a, b, c).region == TriangleRegion::Face) return crossing;
	}

	// 貫いていないなら最近点の組は「線分の端と三角形」か「線分と三角形の辺」のどれか
	Vector3 nearestOnSegment{ _start };
	float minDistanceSquared{ std::numeric_limits<float>::infinity() };
	const auto consider = [&nearestOnSegment, &minDistanceSquared](const Vector3& _onSegment, const Vector3& _onTriangle)
		{
			const float distanceSquared{ Vector3::DistanceSquared(_onSegment, _onTriangle) };
			if (distanceSquared < minDistanceSquared)
			{
				minDistanceSquared = distanceSquared;
				nearestOnSegment = _onSegment;
			}
		};

	// 線分の両端と三角形
	consider(_start, ClosestPointOnTriangle(_start, a, b, c).point);
	consider(_end, ClosestPointOnTriangle(_end, a, b, c).point);

	// 線分と三角形の3辺
	const SegmentPair pairAB{ ClosestSegmentPair(_start, _end, a, b) };
	consider(pairAB.first, pairAB.second);
	const SegmentPair pairBC{ ClosestSegmentPair(_start, _end, b, c) };
	consider(pairBC.first, pairBC.second);
	const SegmentPair pairCA{ ClosestSegmentPair(_start, _end, c, a) };
	consider(pairCA.first, pairCA.second);

	return nearestOnSegment;

}

float  ClosestPointFunction::ClosestRatioOnSegmentToBox(const Vector3& _start, const Vector3& _end, const Box& _box)
{
	// Boxの逆回転でカプセル中心軸をBoxローカル空間へ移す 回転したOBBを、軸に沿ったAABBとして計算できるようにする
	const Quaternion inverse{ Vector4{ -_box.rotation.x, -_box.rotation.y, -_box.rotation.z, _box.rotation.w } };
	const Vector3 a{ inverse.RotateVector(_start - _box.center) };
	const Vector3 b{ inverse.RotateVector(_end - _box.center) };
	const Vector3 direction{ b - a }; // Boxローカル空間でのカプセル中心軸方向

	// X・Y・Zを同じループで処理できるよう配列化する
	const std::array<float, 3> start{ a.x, a.y, a.z };
	const std::array<float, 3> dir{ direction.x, direction.y, direction.z };
	const std::array<float, 3> half{ _box.halfSize.x, _box.halfSize.y, _box.halfSize.z };

	// 線分上の割合tにある点とAABBとの距離の二乗を求める t=0が始点、t=1が終点
	// 座標をBox範囲へclampすると その点に最も近いBox上の点になる
	const auto distanceSquaredAt = [&](float _t)
		{
			const Vector3 point{ a + direction * _t };
			const Vector3 nearest{
				std::clamp(point.x, -half[0], half[0]),
				std::clamp(point.y, -half[1], half[1]),
				std::clamp(point.z, -half[2], half[2])
			};
			return (point - nearest).LengthSquared();
		};

	// 線分上で「最も近いBoxの面」が変わる境界tを保存する
	// Boxの6面と線分の両端を合わせ、境界は最大8個になる
	std::array<float, 8> cuts{};
	int cutCount{ 2 };
	// 線分の始点t=0と終点t=1は必ず調査対象に含める
	cuts[0] = 0.0f;
	cuts[1] = 1.0f;
	for (int axis = 0; axis < 3; ++axis)
	{
		// この軸方向へ動かない線分は面を横切らず、除算もできないため飛ばす。
		if (std::abs(dir[axis]) <= Math::EPSILON) continue;
		// 各軸について、Boxのマイナス側とプラス側の面を調べる。
		for (const int sign : { -1, 1 })
		{
			// start+dir*t=sign*halfをtについて解き線分が面を横切る割合を求める。
			const float t{ (static_cast<float>(sign) * half[axis] - start[axis]) / dir[axis] };
			// 線分内の境界だけ追加する。両端の0と1は登録済み。
			if (t > 0.0f && t < 1.0f) cuts[cutCount++] = t;
		}
	}
	// 始点から終点へ向かう順に並べ、隣り合う値を一つの計算区間として扱う。
	std::sort(cuts.begin(), cuts.begin() + cutCount);

	// 始点を最初の候補としよりBoxに近いtが見つかるたびに更新する
	float nearestT{ cuts[0] };
	float minDistanceSquared{ distanceSquaredAt(nearestT) };

	const auto consider = [&](float _t)
		{
			const float distanceSquared{ distanceSquaredAt(_t) };
			if (distanceSquared < minDistanceSquared)
			{
				minDistanceSquared = distanceSquared;
				nearestT = _t;
			}
		};

	// 面を横切る境界そのものも最短位置になる可能性があるため調べる。
	for (int i = 1; i < cutCount; i++)
	{
		consider(cuts[i]);
	}

	// 各区間の内部に存在する最短位置を調べる。
	// 区間内では各軸がBoxの内側か外側かが変わらず、距離二乗は二次式になる。
	for (int i = 0; i + 1 < cutCount; i++)
	{
		const float left{ cuts[i] };
		const float right{ cuts[i + 1] };

		// 角を同時に横切ると境界が重複するため、幅のない区間は飛ばす。
		if (right <= left) continue;

		// 区間中央を代表点にし、各軸がBoxのどの面より外側かを判定する。
		const float middle{ (left + right) * 0.5f };
		float numerator{ 0.0f };
		float denominator{ 0.0f };

		for (int axis = 0; axis < 3; axis++)
		{
			const float value{ start[axis] + dir[axis] * middle };
			float face{};

			// Box外にある軸だけ距離へ寄与する。内側の軸は最近点と同じなので無視する。
			if (value < -half[axis]) face = -half[axis];
			else if (value > half[axis]) face = half[axis];
			else continue;

			// 距離二乗D(t)^2を微分した式の係数を集める。
			// 最小位置はt=-numerator/denominatorで求められる。
			numerator += dir[axis] * (start[axis] - face);
			denominator += dir[axis] * dir[axis];
		}

		// 求めた最小位置を現在の区間内へ制限して比較する。
		if (denominator > 0.0f) consider(std::clamp(-numerator / denominator, left, right));
	}
	return nearestT;
}
