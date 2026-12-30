#pragma once
#include <windows.h>
#include <dxgiformat.h>
#include "GraphicsType.h"

// DX12の初期化や描画に関する定数を作成する
constexpr size_t HEAP_COUNT{ 3 }; // 用意するヒープの数
constexpr size_t FRAME_BUFFER_COUNT{ 2 }; // バッファ数
constexpr size_t SHADERVISIBLE_SLOT_COUNT{ 2048 }; // GPU可視のスロット数
constexpr size_t RTV_SLOT_COUNT{ 64 }; // GPU非可視のスロット数(RenderTargetView)
constexpr size_t DSV_SLOT_COUNT{ 16 }; // GPU非可視のスロット数(DepthStencilView)
constexpr size_t GBUFFER_RESOURCE_COUNT{ 2 }; // GBufferが持つリソースの枚数
constexpr float GBUFFER_CLEAR_COLOR[4]{ 0.0f, 0.0f, 0.0f, 0.0f }; // GBufferを消す時の値
constexpr size_t QUAD_VERT_INDEXES{ 6 }; // Quadを描画するときの頂点インデックス数
constexpr size_t CUBE_VERT_INDEXES{ 36 }; // cubeを描画するときの頂点インデックス数
constexpr size_t MAX_SPRITE_COUNT{ 1024 }; // 登録できる最大のスプライト数
constexpr size_t MAX_SHAPE_COUNT{ 1024 }; // 登録できる最大の基礎画像数
constexpr size_t MAX_PRIMITIVE_3D_INSTANCE_COUNT{ 8192 }; // 1フレームに登録できる3D基礎図形インスタンスの総数
constexpr size_t MAX_VFX_VERTEX_COUNT{ 8192 }; // 1フレームのVFXの頂点上限
constexpr size_t MAX_VFX_DRAW_COUNT{ 256 }; // 登録できるVFXの描画命令
constexpr size_t MAX_VFX_PLAY_SLOT_COUNT{ 256 }; // 全定義を合わせたVFX再生枠の上限
constexpr size_t CIRCLE_DIVISION{ 32 }; // 円を描画するときの三角形分割数
constexpr size_t MAX_CB_PER_FRAME{ 256 }; // フレーム内で使える定数バッファの最大数
constexpr size_t MAX_BONE_NUM{ 256 }; // 最大ボーン数
constexpr size_t MAX_TEXTURE_COUNT{ 1024 }; // 最大画像ロード数
constexpr size_t MAX_MODEL_COUNT{ 2048 }; // 最大モデルロード数
constexpr size_t MAX_MODEL_RENDER_COMMAND_COUNT{ 256 }; // 1フレーム内で可能な描画命令登録数
constexpr size_t MAX_GPU_BUFFER_COUNT{ 256 }; // 登録できるGPUBufferの最大数
constexpr size_t MAX_COMPUTE_DISPATCH_COUNT{ 256 }; // 1フレームに登録できるCompute実行要求数
constexpr size_t MAX_MODEL_DRAW_PACKET_COUNT{ 2048 }; // 全サブメッシュの上限
constexpr UINT SHADOW_MAP_RESOLUTION{ 2048 }; // 影の解像度
constexpr UINT INVALID_INDEX{ UINT_MAX }; // Descriptorハンドルのindex無効値
constexpr size_t MAX_RENDER_TARGET_COUNT{ 32 }; // 登録できるRenderTargetの最大数
constexpr size_t SCENE_COLOR_TARGET_COUNT{ 2 }; // PostEffectで読む画像と書く画像を交互に使うための枚数
constexpr size_t MAX_POST_EFFECT_COUNT{ 16 }; // 1フレームに掛けられるPostEffectの最大数
constexpr size_t BLOOM_LEVEL_COUNT{ 6 }; // Bloomで半分ずつ縮める回数
constexpr DXGI_FORMAT SCENE_COLOR_FORMAT{ DXGI_FORMAT_R16G16B16A16_FLOAT }; // sceneRTとそこへ描くPSOのformat
constexpr DXGI_FORMAT FINAL_OUTPUT_FORMAT{ DXGI_FORMAT_R8G8B8A8_UNORM_SRGB }; // 最後の描き先としてのformat
constexpr size_t MAX_CUSTOM_SHADER_COUNT{ 128 }; // 登録できるShaderの最大数
constexpr size_t MAX_MATERIAL_COUNT{ 256 }; // 登録できるmaterialの最大数
constexpr size_t MAX_COMPUTE_PIPELINE_COUNT{ 64 }; // 登録できるComputePipelineの最大数
constexpr size_t MATERIAL_PARAMETER_SLOT_COUNT{ 4 }; // materialが保持できるユーザーパラメータスロット数
constexpr size_t MATERIAL_RESOURCE_PARAMETER_SLOT_COUNT{ 4 }; // materialが保持できるユーザーリソーススロット数
constexpr UINT MATERIAL_PARAMETER_REGISTER_BASE{ 0 }; // ユーザーパラメータが使用するHLSL側の先頭レジスタのベース番号
constexpr UINT MATERIAL_TEXTURE_REGISTER_BASE{ 0 }; // ユーザーテクスチャが使用するHLSL側の先頭レジスタのベース番号
constexpr UINT USER_DEFINE_REGISTER_SPACE_NUM{ 1 }; // ユーザーが定義したマテリアルパラメータが置かれるレジスタースペース番号
constexpr size_t SPRITE_BATCH_COUNT{ 2 }; // 現在存在するspritebatchの数(backとforground)
constexpr size_t MAX_ANIM_INSTANCE_COUNT{ 1024 }; // 同時に存在できるアニメーション個体数
constexpr UINT PRIMITIVE_3D_SPHERE_SLICE_COUNT{ 32 }; // 3D球体の横方向分割数
constexpr UINT PRIMITIVE_3D_SPHERE_STACK_COUNT{ 16 }; // 3D球体の縦方向の分割数
constexpr UINT PRIMITIVE_3D_CYLINDER_DIVISION{ 32 }; // 3D円柱の円周方向分割数
constexpr UINT64 DEFAULT_UPLOAD_PAGE_SIZE{ 4ull * 1024 * 1024 }; // 通常の転送用Pageの容量 4Mib
constexpr UINT64 MAX_UPLOAD_POOL_BYTES{ 256ull * 1024 * 1024 }; // 転送用Bufferの確保容量の合計上限256Mib
// 1フレームで発生しうるMaterialParamerter更新の最大数
// 全Spriteが別Runかつ4スロット全使用する最悪条件に全PostEffectの4スロットとBloomの描画回数(縮める回数と広げる回数)を追加する
constexpr size_t MAX_MATERIAL_PARAMETER_UPDATE_PER_FRAME{ MAX_SPRITE_COUNT * SPRITE_BATCH_COUNT * MATERIAL_PARAMETER_SLOT_COUNT + MAX_POST_EFFECT_COUNT * MATERIAL_PARAMETER_SLOT_COUNT + BLOOM_LEVEL_COUNT * 2 };
// 全Modelが別のPacketかつ全て異なる値の場合の最悪条件の4スロット + 1ゼロダミー用
constexpr size_t MAX_MODEL_MATERIAL_PARAMETER_UPDATE_PER_FRAME{ MAX_MODEL_DRAW_PACKET_COUNT * MATERIAL_PARAMETER_SLOT_COUNT + 1 };
