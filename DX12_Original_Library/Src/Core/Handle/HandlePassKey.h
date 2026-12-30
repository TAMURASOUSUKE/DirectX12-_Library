#pragma once

class GraphicsResourceManager;
class SoundResourceManager;
class AnimationSystem;
class UIButtonSystem;
class VFXPlaySystem;
class PhysicsSystem;
class BlackboardSystem;
class BehaviorTreeSystem;
class NavigationSystem;
class NavAirSystem;
class NavMoverSystem;
class VFXEffectPlayer;
class VFXEffectSystem;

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
	friend class BlackboardSystem;
	friend class BehaviorTreeSystem;
	friend class NavigationSystem;
	friend class NavAirSystem;
	friend class NavMoverSystem;
	friend class VFXEffectPlayer;
	friend class VFXEffectSystem;
};
