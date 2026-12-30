#pragma once
#include <memory>
#include <span>
#include <string>
#include "VFXLayer.h"

class VFXPlaySystem;

// 使える層の種類を名前で引く
namespace VFXLayerRegistry
{
	// 使える種類を全部返す
	std::span<const VFXLayerKind> GetKinds();
	// 名前から層を作る 知らない名前ならnullptr
	std::unique_ptr<VFXLayer> Create(const std::string& _name, VFXPlaySystem& _playSystem);
}
