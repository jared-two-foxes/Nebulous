#pragma once

#include <Nebulae/Alpha/Shaders/UniformDefinition.h>
#include <string_view>

namespace Nebulae
{
inline std::string_view UniformBaseName( std::string_view name )
{
  if ( name.ends_with( "[0]" ) )
    name.remove_suffix( 3 );
  return name;
}

// GL reflection may expose an array under its base name or its first element.
inline UniformDefinitionMap::const_iterator FindUniformDefinition( const UniformDefinitionMap& schema,
                                                                  const std::string& name )
{
  auto exact = schema.find( name );
  if ( exact != schema.end() )
    return exact;
  const auto base = UniformBaseName( name );
  return schema.find( base.size() == name.size() ? name + "[0]" : std::string( base ) );
}
} // namespace Nebulae
