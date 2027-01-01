#ifndef NEBULAE_BETA_SPRITEBATCH_SPRITEBATCH_H_
#define NEBULAE_BETA_SPRITEBATCH_SPRITEBATCH_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>

#include <array>
#include <vector>

namespace Nebulae
{
class HardwareBuffer;
class InputLayout;
class Texture;
class SubTexture;
class RenderSystem;
class Material;

struct GlyphState
{
  Point upperLeft;
  Point lowerRight;
  Colour colour;
  const SubTexture* sub_texture;
  Real depth;
  Real rotation;


  GlyphState() : upperLeft( 0, 0 ), lowerRight( 0, 0 ), colour( CLR_WHITE ), sub_texture( nullptr ), rotation( 0 ) {}

  GlyphState( const Point& ul, const Point& lr )
    : upperLeft( ul ), lowerRight( lr ), colour( CLR_WHITE ), sub_texture( nullptr ), rotation( 0 )
  {
  }

  GlyphState( GlyphState&& other )
  {
    upperLeft = other.upperLeft;
    lowerRight = other.lowerRight;
    colour = other.colour;
    sub_texture = other.sub_texture;

    other.sub_texture = nullptr;
  }
};

/// Batches textured quads. Where quads overlap, they are drawn in the order they were added. Quads that share a
/// texture are submitted together when that cannot change the picture.
class SpriteBatch
{
public:
#define MAX_VERTICES_PER_BUFFER 2048

public:
  struct QuadVertex
  {
    QuadVertex() {}

    QuadVertex( const Point& point, [[maybe_unused]] float depth, const Colour& color,
                const Vector4& textureCoordinates )
      : position( point.x, point.y, -10 /*depth*/, 1.0f ),
        colour( static_cast<float>( color.r ) / 255.f, static_cast<float>( color.g ) / 255.f,
                static_cast<float>( color.b ) / 255.f, static_cast<float>( color.a ) / 255.f ),
        textureCoordinates( textureCoordinates )
    {
    }

    QuadVertex( QuadVertex&& other ) = default;
    QuadVertex& operator=( QuadVertex&& other ) = default;
    QuadVertex( const QuadVertex& a ) = default;
    QuadVertex& operator=( const QuadVertex& a ) = default;

    Vector4 position;
    Vector4 colour;
    Vector4 textureCoordinates;
  };

private:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;

  /// Vertices that share a texture and are submitted by one draw.
  struct Run
  {
    const Texture* texture;
    std::vector<QuadVertex> vertices;
    Point lower; ///< Smallest corner of the area covered by the quads.
    Point upper; ///< Largest corner of that area.
  };

  /// Returns the run that a quad covering lower to upper can join without changing what is drawn on top of what.
  Run& FindRun( const Texture* texture, const Point& lower, const Point& upper );

  /// Queues a quad whose corners are lower left, lower right, upper left, upper right, from the bottom left.
  void AddVertices( const std::array<Point, 4>& corners, const Colour& colour, const Texture* texture,
                    const Vector2& minCoord, const Vector2& maxCoord, Real depth );

private:
  RenderSystemPtr m_renderDevice;
  std::unique_ptr<Material> m_material;
  HardwareBuffer* m_buffer{ nullptr };
  InputLayout* m_inputLayout{ nullptr };
  RenderStream m_stream; ///< Reused for each draw.
  std::vector<Run> m_runs; ///< In draw order.

public:
  SpriteBatch( const RenderSystemPtr& m_renderSystem ); //< This should take the window not the device?

  ~SpriteBatch();
  bool Init();

  void AddQuad( GlyphState* state, std::size_t count );
  void AddQuad( const Nebulae::Point& upperLeft, const Nebulae::Point& lowerRight, const Colour& colour = CLR_WHITE,
                const SubTexture* texture = nullptr, Real depth = 0.0f, Real rotation = 0.0f );
  /// A quad with any four corners, in window pixels: upper left, upper right, lower left, lower right.
  void AddQuad( const std::array<Point, 4>& corners, const Colour& colour, const Texture* texture,
                const Vector2& minCoord, const Vector2& maxCoord );

  void Flush();
  void Draw();
};

} // namespace Nebulae

#endif // NEBULAE_BETA_SPRITEBATCH_SPRITEBATCH_H_
