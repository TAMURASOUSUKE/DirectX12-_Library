#pragma once
#include <stack>
#include <vector>
#include "../Core/Handle/AnimInstanceHandle.h"
#include "../Graphics/GraphicsInternalType.h"

// 3Dアニメーション個体の生成・検索・破棄を管理する
class AnimationSystem
{
public:
	AnimationSystem() = default;
	~AnimationSystem() = default;

	AnimationSystem(const AnimationSystem& _other) = delete;
	AnimationSystem& operator=(const AnimationSystem& _other) = delete;

	// 台帳の初期化
	void Setup();

	// 台帳と全アニメーション個体を破棄する
	void Shutdown();

	// モデルを基にアニメーション個体を作成する
	AnimInstanceHandle Create(ModelHandle _modelHandle);

	// 選択したアニメーションを先頭から再生する
	bool Play(AnimInstanceHandle _handle, int _clipIndex, bool _isLoop, float _playbackSpeed = 1.0f);

	// 選択したアニメーションを指定した区間で再生する
	bool PlayRange(AnimInstanceHandle _handle, int _clipIndex, float _startTime, float _endTime, bool _isLoop, float _playbackSpeed = 1.0f);

	// ポーズされているアニメーションを再開する
	bool ResumePlay(AnimInstanceHandle _handle);

	// 選択したアニメーションの再生を停止して最初に戻す
	bool Stop(AnimInstanceHandle _handle);

	// 選択したアニメーションの再生を停止して維持する
	bool Pause(AnimInstanceHandle _handle);

	// 再生時刻を進めて現在の姿勢を更新する
	bool Update(AnimInstanceHandle _handle, float _deltaTime);

	// 非ループアニメーションが終了したか
	bool IsFinished(AnimInstanceHandle _handle);

	// 指定したアニメーションの再生速度を変更する(負数なら逆再生)
	bool SetAnimPlaybackSpeed(AnimInstanceHandle _handle, float _playbackSpeed);

	// 現在のアニメーションから指定したアニメーションに滑らかに遷移する
	bool CrossFade(AnimInstanceHandle _handle, int _clipIndex, float _duration, bool _isLoop, float _playbackSpeed = 1.0f);

	// 世代付きハンドルから個体データを
	AnimInstanceData* Lookup(AnimInstanceHandle _handle);

	// ハンドルとモデル空間の行列を返す
	bool GetBoneMatrix(AnimInstanceHandle _handle, int _boneIndex, Mat4x4& _outMatrix);

	// Socket番号からモデル空間の行列を返す
	bool GetSocketMatrix(AnimInstanceHandle _handle, int _socketIndex, Mat4x4& _outMatrix);

	// Root Motionを取り出すBoneを設定するとそのBoneの水平移動は姿勢から抜かれ移動量としてたまる
	bool SetRootMotionBone(AnimInstanceHandle _handle, int _boneIndex);

	// たまっているRoot Motionの移動量(モデル空間 水平のみ)を受け取り0に戻す
	bool ConsumeRootMotion(AnimInstanceHandle _handle, Vector3& _outDelta);

	// アニメーション個体を破棄して席を返却する
	bool Destroy(AnimInstanceHandle _handle);

private:

	// 行列化する前のボーン1本分のローカル姿勢
	using BoneLocalPose = AnimBoneLocalPose;

	// 個体の現在時刻のローカル姿勢を求める(クロスフェード中は混ぜた姿勢) 戻り値は内部キャッシュを指す
	const std::vector<BoneLocalPose>* ComputeFinalLocalPose(AnimInstanceData& _instance, const ModelData& _model);

	// 個体の現在時刻からグローバル姿勢とスキニング行列を計算する
	void UpdateGlobalPose(AnimInstanceData& _instance);
	
	// クリップをボーン毎のローカルTRSとしてサンプリングする
	void SampleAnimationTRS(const Animation& _animation, const std::vector<Bone>& _bones, float _time, std::vector<BoneLocalPose>& _outPoses);

	// クリップの指定時刻でのBoneの平行移動を読む(チャンネルが無ければバインド時の値)
	static Vector3 SampleBoneTranslation(const Animation& _animation, const std::vector<Bone>& _bones, int _boneIndex, float _time);

	// 再生時刻が_previousTimeから_currentTimeへ進んだ間のBoneの水平移動を返す(フラグがあればY軸も取り出す)
	static Vector3 ComputeRootMotionDelta(const Animation& _animation, const std::vector<Bone>& _bones, int _boneIndex, float _previousTime, float _currentTime, float _startTime, float _endTime, bool _isLoop, float _playbackSpeed, bool _isVertical);

	// 1チャンネル内の前後キーフレームを補間する
	static Vector4 SampleChannel(const AnimChannel& _channel, float _time);

private:
	std::vector<AnimInstanceSlot> slots{}; // アニメーション個体の台帳
	std::stack<int> freeList{}; // 解放済みスロット番号

	// 姿勢計算中だけ使う領域(単一スレッド想定なので今後変更する)
	std::vector<Mat4x4> localPoseCache{};

	std::vector<BoneLocalPose> sourcePoseCache{}; // 遷移元のキャッシュ
	std::vector<BoneLocalPose> destinationPoseCache{}; // 遷移先のキャッシュ
	std::vector<BoneLocalPose> blendedPoseCache{}; // ブレンド中のキャッシュ
};
