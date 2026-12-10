#include <Nebulae/Common/Common.h>
#include <Nebulae/Common/Platform/Clock.h>

#include <chrono>

namespace Nebulae
{

struct Clock::ClockImpl
{
  using Timer = std::chrono::steady_clock;

  Timer::time_point start = Timer::now();
  Timer::time_point lastTick = start;
  Timer::duration elapsed = Timer::duration::zero();

  static uint64 ToMicroseconds( Timer::duration duration )
  {
    return static_cast<uint64>( std::chrono::duration_cast<std::chrono::microseconds>( duration ).count() );
  }
};

Clock::Clock() : m_impl( new ClockImpl ) {}

Clock::~Clock() { delete m_impl; }

void Clock::Init() { *m_impl = ClockImpl{}; }

void Clock::MarkThisTick()
{
  const auto current = ClockImpl::Timer::now();
  m_impl->elapsed = current - m_impl->lastTick;
  m_impl->lastTick = current;
}

uint64 Clock::GetAccurateTime() const
{
  return ClockImpl::ToMicroseconds( ClockImpl::Timer::now() - m_impl->start );
}

uint64 Clock::GetElapsedTime() const { return ClockImpl::ToMicroseconds( m_impl->elapsed ); }

uint64 Clock::GetUpTime() const { return ClockImpl::ToMicroseconds( m_impl->lastTick - m_impl->start ); }

} // namespace Nebulae
