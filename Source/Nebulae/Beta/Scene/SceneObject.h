#ifndef NEBULAE_BETA_SCENE_SCENEOBJECT_H_
#define NEBULAE_BETA_SCENE_SCENEOBJECT_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/RenderQueue/UniformProvider.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>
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

struct RenderSlot
{
  const Material* material = nullptr;
  std::unique_ptr<Geometry> geometry;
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
  void SetVisible( bool bVisible );
  /// Replace or add a binding on every existing slot.
  void AddProvider( const std::string& key, UniformProvider provider );
  /// Replace or add a binding only on the selected slot.
  void SetSlotProvider( std::size_t slotIndex, const std::string& key, UniformProvider provider );
  void SetSlotGeometry( std::size_t slotIndex, std::unique_ptr<Geometry> geometry ); ///< The slot takes ownership.
  void SetSlotInputLayout( std::size_t slotIndex, InputLayout* inputLayout );
  void EmitDrawItems( RenderQueue& items, int layer, int depth, const Matrix4* world = nullptr ) const;

}; // SceneObject

} // namespace Nebulae

#endif // NEBULAE_BETA_SCENE_SCENEOBJECT_H_
