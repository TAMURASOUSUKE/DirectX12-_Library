#pragma once

class GraphicsResourceManager;
class SoundResourceManager;
class AnimationSystem;
class UIButtonSystem;
class VFXPlaySystem;
class PhysicsSystem;
class BlackboradSystem;
class BehaviorTreeSystem;

// 必要なものだけが生成できるアクセス用の鍵を作る
class PassKey
{
private:
	PassKey() = default;

	friend class GraphicsResourceManager;
	friend class SoundResourceManager;
	friend class AnimationSystem;
	friend class UIButtonSystem;
	friend class VFXPlaySystem;
	friend class PhysicsSystem;
	friend class BlackboradSystem;
	friend class BehaviorTreeSystem;
};
