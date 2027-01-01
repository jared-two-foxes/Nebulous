/// @file beta_test_renderboundary.cpp
/// Guards the rule in AGENTS.md: Beta renders through RenderStream. Direct RenderSystem rendering calls in
/// Source/Nebulae/Beta have to be on the list below.

#include "gtest/gtest.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <string>
#include <utility>

namespace
{

/// A file, relative to Source/Nebulae/Beta, and a method it calls; mapped to the number of calls.
using Calls = std::map<std::pair<std::string, std::string>, int>;

const Calls AllowedCalls{
  // Clears the frame before any state draws.
  { { "Application/Application.cpp", "Clear" }, 1 },
  // Links a program so that it can be reflected. Nothing is drawn.
  { { "Overlay/ScreenDraw.cpp", "SetShaders" }, 1 },
  { { "Particle/ParticleGroup.cpp", "SetShaders" }, 1 },
  // Sets the state around the whole GUI pass and restores it.
  { { "Gui/WidgetRenderer.cpp", "SetBlendingState" }, 2 },
  { { "Gui/WidgetRenderer.cpp", "SetDepthTest" }, 2 },
  // Draws lines on top of the scene and restores the test.
  { { "PrimitiveBatch/PrimitiveBatch.h", "SetDepthTest" }, 2 },
  // Scissoring has no stream packet; the batch is flushed around it.
  { { "Overlay/OverlayRenderer.cpp", "BeginScissorClipping" }, 1 },
  { { "Overlay/OverlayRenderer.cpp", "EndScissorClipping" }, 1 },
};

/// A loop rather than a regex: MSVC's std::regex runs out of stack on long comments.
std::string WithoutComments( const std::string& source )
{
  std::string code;
  for ( std::size_t i = 0; i < source.size(); )
  {
    const bool line = source.compare( i, 2, "//" ) == 0;
    if ( line || source.compare( i, 2, "/*" ) == 0 )
    {
      const std::size_t end = source.find( line ? "\n" : "*/", i + 2 );
      // A line comment keeps its newline; a block comment loses its closing mark.
      i = end == std::string::npos ? source.size() : end + ( line ? 0 : 2 );
      code += ' ';
    }
    else
    {
      code += source[i++];
    }
  }
  return code;
}

void CountRenderingCalls( const std::string& file, const std::string& source, Calls& calls )
{
  // Names that only the render system uses for a command, whatever it is called on.
  static const std::regex command(
    R"((?:->|\.)\s*(SetShaders|SetUniformBinding|SetVertexBuffers|SetIndexBuffer|SetInputLayout|SetOperationType|)"
    R"(SetRenderTexture|SetDepthTest|SetDepthWrite|SetBlendingState|SetClearColour|BeginScissorClipping|)"
    R"(EndScissorClipping|BeginStencilClipping|EndStencilClipping|DrawIndexed)\s*\()" );
  // Common names, counted only when called on something that looks like a render system.
  static const std::regex onRenderSystem(
    R"(\b\w*(?:[Rr]ender(?:er|Device|System)|[Dd]evice)\w*(?:\(\))?\s*(?:->|\.)\s*(Draw|Clear)\s*\()" );

  const std::string code = WithoutComments( source );
  for ( const std::regex* pattern : { &command, &onRenderSystem } )
  {
    for ( std::sregex_iterator call( code.begin(), code.end(), *pattern ), end; call != end; ++call )
    {
      ++calls[{ file, ( *call )[1].str() }];
    }
  }
}

std::string ReadAll( const std::filesystem::path& path )
{
  std::ifstream stream( path, std::ios::binary );
  return { std::istreambuf_iterator<char>( stream ), std::istreambuf_iterator<char>() };
}

/// The Beta sources from the test's runfiles, by relative path. Windows has only a manifest of them.
std::map<std::string, std::filesystem::path> BetaSources()
{
  std::map<std::string, std::filesystem::path> sources;
  const char* workspace = std::getenv( "TEST_WORKSPACE" );
  const std::string prefix = std::string( workspace ? workspace : "_main" ) + "/Source/Nebulae/Beta/";
  const auto isSource = []( const std::filesystem::path& path )
  { return path.extension() == ".cpp" || path.extension() == ".h"; };

  if ( const char* manifest = std::getenv( "RUNFILES_MANIFEST_FILE" ) )
  {
    std::ifstream stream( manifest );
    for ( std::string line; std::getline( stream, line ); )
    {
      const auto space = line.find( ' ' );
      if ( space != std::string::npos && line.compare( 0, prefix.size(), prefix ) == 0 )
      {
        const std::string relative = line.substr( prefix.size(), space - prefix.size() );
        if ( isSource( relative ) )
        {
          sources[relative] = line.substr( space + 1 );
        }
      }
    }
  }

  const char* runfiles = std::getenv( "RUNFILES_DIR" );
  if ( sources.empty() && runfiles )
  {
    const auto root = std::filesystem::path( runfiles ) / prefix;
    std::error_code error;
    for ( std::filesystem::recursive_directory_iterator file( root, error ), end; file != end; ++file )
    {
      if ( isSource( file->path() ) )
      {
        sources[file->path().lexically_relative( root ).generic_string()] = file->path();
      }
    }
  }
  return sources;
}

std::string Describe( const Calls& calls )
{
  std::string text;
  for ( const auto& [where, count] : calls )
  {
    text += "\n  " + where.first + ": " + where.second + " x" + std::to_string( count );
  }
  return text;
}

} // namespace

TEST( RenderBoundary, TheScannerSeesDirectCallsAndSkipsComments )
{
  const std::string longComment =
    "/*" + std::string( 100000, '*' ) + "\n renderer->SetDepthWrite( false ); */\n";
  Calls calls;
  CountRenderingCalls( "x.cpp", longComment, calls );
  EXPECT_TRUE( calls.empty() ) << Describe( calls );

  CountRenderingCalls( "x.cpp",
                       "m_renderDevice->Draw( 6, 0 );\n"
                       "renderer.SetUniformBinding( world, matrix );\n"
                       "m_pRenderSystem->\n  SetShaders( a, b );\n"
                       "// m_renderDevice->DrawIndexed( 6, 0, 0 );\n"
                       "/* renderer->SetDepthTest( false ); */\n"
                       "m_batcher->Draw();\n"
                       "items.Clear();\n",
                       calls );

  const Calls expected{ { { "x.cpp", "Draw" }, 1 },
                        { { "x.cpp", "SetShaders" }, 1 },
                        { { "x.cpp", "SetUniformBinding" }, 1 } };
  EXPECT_EQ( expected, calls ) << Describe( calls );
}

TEST( RenderBoundary, BetaMakesOnlyTheAllowedDirectRenderingCalls )
{
  const auto sources = BetaSources();
  ASSERT_GT( sources.size(), 50u ) << "The Beta sources were not found in the runfiles.";

  Calls calls;
  for ( const auto& [relative, path] : sources )
  {
    CountRenderingCalls( relative, ReadAll( path ), calls );
  }

  EXPECT_EQ( AllowedCalls, calls ) << "Render through a RenderStream, or see AGENTS.md about the allowed calls."
                                   << "\nFound:" << Describe( calls );
}
