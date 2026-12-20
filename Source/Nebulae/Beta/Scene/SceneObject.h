#ifndef NEBULAE_BETA_SCENE_SCENEOBJECT_H_
#define NEBULAE_BETA_SCENE_SCENEOBJECT_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/RenderQueue/UniformProvider.h>
#include <Nebulae/Beta/RenderQueue/DrawItemList.h>
#include <Nebulae/Beta/RenderQueue/SortKey.h>
#include <Nebulae/Beta/Scene/Geometry.h>

#include <memory>

namespace Nebulae
{

// Forward Deceleration
class Camera;
class Material;
class InputLayout;
class RenderSystem;
class SceneNode;
class Texture;

struct SpriteFrameState
{
  Vector2 size;
  Vector2 offset;
  Vector2 minUv;
  Vector2 maxUv;
  const Texture* diffuseTexture = nullptr;
};

struct RenderSlot
{
  const Material* material = nullptr;
  Geometry* geometry = nullptr;
  std::unique_ptr<Geometry> ownedGeometry; ///< Set when the slot owns `geometry`; null when it is borrowed.
  InputLayout* inputLayout = nullptr;
  std::vector<std::pair<std::string, UniformProvider>> providers;
};

/**
 *  An object that represents a single render operation at the specified scene node location.
 *
 *  @issues
 *    Reintroduce the concept of subobjects here such that we can have multiple objects
 *    using the same material attached to a single node.
 */
class SceneObject
{
public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;

private:
  static int ms_nextIdentifier;

  int m_identifier;
  SceneNode* m_node;
  bool m_visible;
  std::vector<RenderSlot> m_slots;
  SpriteFrameState m_spriteFrameState;

public:
  explicit SceneObject( SceneNode* parent );
  ~SceneObject();

  // Providers may capture pointers to this object's state.
  SceneObject( const SceneObject& ) = delete;
  SceneObject& operator=( const SceneObject& ) = delete;
  SceneObject( SceneObject&& ) = delete;
  SceneObject& operator=( SceneObject&& ) = delete;

  int GetIdentifier() const;
  SceneNode* GetNode() const;
  bool IsVisible() const;
  std::size_t AddSlot( const Material* material );
  std::size_t GetSlotCount() const;
  const RenderSlot& GetSlot( std::size_t index ) const;
  SpriteFrameState& GetSpriteFrameState();
  void SetVisible( bool bVisible );
  void AddProvider( const std::string& key, UniformProvider provider );
  void SetSlotGeometry( std::size_t slotIndex, Geometry* geometry ); ///< Borrows; the caller keeps ownership.
  void SetSlotGeometry( std::size_t slotIndex, std::unique_ptr<Geometry> geometry ); ///< The slot takes ownership.
  void SetSlotInputLayout( std::size_t slotIndex, InputLayout* inputLayout );
  void EmitDrawItems( DrawItemList& items, int layer, int depth );

}; // SceneObject

} // namespace Nebulae

#endif // NEBULAE_BETA_SCENE_SCENEOBJECT_H_
