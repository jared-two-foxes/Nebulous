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

struct ProviderState
{
  virtual ~ProviderState() = default;
};

// Preserve the key/callback pair interface when a provider is decorated.
struct SlotProvider
{
  std::string first;
  UniformProvider second;
  std::weak_ptr<ProviderState> updateHandle;
};

struct RenderSlot
{
  const Material* material = nullptr;
  std::unique_ptr<Geometry> geometry;
  InputLayout* inputLayout = nullptr;
  std::vector<SlotProvider> providers;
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
  void AddProvider( const std::string& key, UniformProvider provider );
  void SetSlotProvider( std::size_t slotIndex, const std::string& key, UniformProvider provider,
                        std::weak_ptr<ProviderState> updateHandle = {} );
  void SetSlotGeometry( std::size_t slotIndex, std::unique_ptr<Geometry> geometry ); ///< The slot takes ownership.
  void SetSlotInputLayout( std::size_t slotIndex, InputLayout* inputLayout );
  void EmitDrawItems( DrawItemList& items, int layer, int depth );

}; // SceneObject

} // namespace Nebulae

#endif // NEBULAE_BETA_SCENE_SCENEOBJECT_H_
