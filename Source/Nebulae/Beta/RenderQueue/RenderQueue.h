#ifndef NEBULAE_BETA_RENDERQUEUE_RENDERQUEUE_H_
#define NEBULAE_BETA_RENDERQUEUE_RENDERQUEUE_H_

#include <Nebulae/Beta/RenderQueue/DrawItem.h>
#include <Nebulae/Common/Common.h>
#include <cstddef>
#include <vector>
#include <algorithm>
#include <utility>

namespace Nebulae
{

// Per-view submissions from any producer. Equal keys retain their insertion order.
class RenderQueue
{
public:
  void Add( DrawItem item ) { m_Items.push_back( std::move( item ) ); }

  void Sort()
  {
    std::stable_sort( m_Items.begin(), m_Items.end(),
                      []( const DrawItem& a, const DrawItem& b ) { return a.sortKey < b.sortKey; } );
  }

  void Clear() { m_Items.clear(); }

  std::size_t Size() const { return m_Items.size(); }

  DrawItem& operator[]( std::size_t index ) { return m_Items[index]; }

  const DrawItem& operator[]( std::size_t index ) const { return m_Items[index]; }

private:
  std::vector<DrawItem> m_Items;
};

// Source compatibility for existing particle and application producers.
using DrawItemList = RenderQueue;

} // namespace Nebulae

#endif // NEBULAE_BETA_RENDERQUEUE_RENDERQUEUE_H_
