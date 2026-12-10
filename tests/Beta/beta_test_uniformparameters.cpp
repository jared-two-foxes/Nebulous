#include "gtest/gtest.h"

#include <cstdlib>
#include <filesystem>

namespace
{
std::filesystem::path WorkspaceRoot()
{
  const char* runfiles = std::getenv( "TEST_SRCDIR" );
  const char* workspace = std::getenv( "TEST_WORKSPACE" );
  if ( runfiles && workspace )
  {
    const auto root = std::filesystem::path( runfiles ) / workspace;
    if ( std::filesystem::exists( root / "Source/Nebulae/Beta/Scene/SceneObject.h" ) )
      return root;
  }

  std::filesystem::path sourcePath( __FILE__ );
  if ( sourcePath.is_relative() )
    sourcePath = std::filesystem::absolute( sourcePath );

  for ( std::filesystem::path path = sourcePath.parent_path(); !path.empty(); path = path.parent_path() )
  {
    if ( std::filesystem::exists( path / "MODULE.bazel" ) )
      return path;

    if ( path == path.parent_path() )
      break;
  }

  return {};
}
} // namespace

TEST( UniformParameters, LegacyFilesAreRemoved )
{
  const std::filesystem::path root = WorkspaceRoot();
  ASSERT_FALSE( root.empty() ) << "Could not locate workspace root from the test source path.";

  EXPECT_FALSE( std::filesystem::exists( root / "Source/Nebulae/Beta/Scene/UniformParameters.h" ) );
  EXPECT_FALSE( std::filesystem::exists( root / "Source/Nebulae/Beta/Scene/UniformParameters.cpp" ) );
}
