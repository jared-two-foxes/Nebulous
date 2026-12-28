#pragma once

#include <memory>

namespace Nebulae
{
class ParameterBlock;

// Only ParameterBlock can publish storage. A mutable shared_ptr cannot be submitted.
class ParameterSnapshot
{
  friend class ParameterBlock;
  std::shared_ptr<const ParameterBlock> m_block;

  explicit ParameterSnapshot( std::shared_ptr<const ParameterBlock> block ) : m_block( std::move( block ) ) {}

public:
  ParameterSnapshot() = default;
  const ParameterBlock* get() const { return m_block.get(); }
  const ParameterBlock& operator*() const { return *m_block; }
};
} // namespace Nebulae
