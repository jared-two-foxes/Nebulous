#ifndef NEBULAE_ALPHA_RESOURCE_RESOURCEFACTORY_H_
#define NEBULAE_ALPHA_RESOURCE_RESOURCEFACTORY_H_

#include <Nebulae/Alpha/Resource/Resource.h>

namespace Nebulae
{

class RenderSystem;

template <class T> class ResourceFactory
{
private:
  RenderSystem& m_renderSystem;
  std::vector<T*> m_resources;

public:
  ResourceFactory( RenderSystem& renderSystem );
  virtual ~ResourceFactory();

  const std::vector<T*>& GetResources() const;
  T* FindByIdentifier( int32 identifier ) const;
  T* FindByName( const char* name ) const;

  T* Create( const char* name );

  /** Deletes a resource this factory made.  Anything else, including null, is ignored. */
  void Destroy( T* resource );

private:
  bool AddToLists( T* resource );
};


template <class T> ResourceFactory<T>::ResourceFactory( RenderSystem& renderSystem ) : m_renderSystem( renderSystem ) {}

template <class T> ResourceFactory<T>::~ResourceFactory()
{
  for ( std::size_t i = 0, n = m_resources.size(); i < n; ++i )
  {
    delete m_resources[i];
  }
  m_resources.clear();
}


template <class T> const std::vector<T*>& ResourceFactory<T>::GetResources() const { return m_resources; }

template <class T> T* ResourceFactory<T>::FindByIdentifier( int32 identifier ) const
{
  auto end_it = m_resources.end();
  for ( auto it = m_resources.begin(); it != end_it; ++it )
  {
    if ( ( *it )->GetIdentifier() == identifier )
    {
      return static_cast<T*>( *it );
    }
  }

  return nullptr;
}

template <class T> T* ResourceFactory<T>::FindByName( const char* name ) const
{
  auto end_it = m_resources.end();
  for ( auto it = m_resources.begin(); it != end_it; ++it )
  {
    if ( ( *it )->GetName().compare( name ) == 0 )
    {
      return static_cast<T*>( *it );
    }
  }

  return NULL;
}

template <class T> T* ResourceFactory<T>::Create( const char* name )
{
  // If the resource was requested without a name then give an auto generated name.
  std::string adjustedName = name == nullptr ? "" : name;
  if ( trim( adjustedName ) == "" )
  {
    char temp[64];
    static int randomResourceNumberCounter = 0;
    sprintf( temp, "res_guid_%d", randomResourceNumberCounter++ );
    adjustedName = temp;
  }

  // Attempt to find a resource with the matching name, returning it if found.
  T* resource = FindByName( adjustedName.c_str() );
  if ( resource )
  {
    NE_ASSERT( resource != NULL, "Resource with name already exists." );
    return resource;
  }

  // Create resource & add it to the internal lists.
  resource = new T( adjustedName, &m_renderSystem );
  if ( resource && AddToLists( resource ) )
  {
    return resource;
  }

  // Failed to add the resource, delete it and return NULL.
  delete resource;
  return NULL;
}


template <class T> void ResourceFactory<T>::Destroy( T* resource )
{
  for ( auto it = m_resources.begin(); it != m_resources.end(); ++it )
  {
    if ( *it == resource )
    {
      m_resources.erase( it );
      delete resource;
      return;
    }
  }
}


template <class T> bool ResourceFactory<T>::AddToLists( T* resource )
{
  m_resources.push_back( resource ); // should never fail.
  return true;
}

} // namespace Nebulae

#endif // NEBULAE_ALPHA_RESOURCE_RESOURCEFACTORY_H_
