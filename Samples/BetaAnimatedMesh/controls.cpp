#include "controls.h"

#include <algorithm>
#include <cstdio>

namespace Nebulae::BetaAnimatedMesh
{
namespace
{

constexpr std::size_t MaxNumberedClips = 9;
constexpr std::size_t MaxListedEntries = 3;

template <typename... Args> std::string Format( const char* format, Args... args )
{
  char text[128];
  std::snprintf( text, sizeof( text ), format, args... );
  return text;
}

const char* Name( PlaybackState state )
{
  switch ( state )
  {
  case PlaybackState::Empty:
    return "Empty";
  case PlaybackState::Playing:
    return "Playing";
  case PlaybackState::Paused:
    return "Paused";
  case PlaybackState::Finished:
    return "Finished";
  }
  return "";
}

std::string Plays( const AnimationPlayer::Entry& entry )
{
  return entry.plays == AnimationPlayer::Forever ? "loop" : "x" + std::to_string( entry.plays );
}

} // namespace

std::optional<Command> CommandForKey( KeyCode key, uint32 codePoint )
{
  using Type = Command::Type;
  if ( codePoint >= '1' && codePoint <= '9' )
  {
    return Command{ Type::QueueClip, codePoint - '1' };
  }
  switch ( codePoint )
  {
  case 'n':
  case 'N':
    return Command{ Type::Skip };
  case 'r':
  case 'R':
    return Command{ Type::ToggleRepeat };
  case 'c':
  case 'C':
    return Command{ Type::Clear };
  case ' ':
    return Command{ Type::TogglePause };
  case '+':
  case '=':
    return Command{ Type::Faster };
  case '-':
    return Command{ Type::Slower };
  default:
    break;
  }
  switch ( key )
  {
  case VKC_TAB:
    return Command{ Type::SelectNextDoll };
  case VKC_BACKSPACE:
    return Command{ Type::RemoveLast };
  case VKC_UP:
    return Command{ Type::Faster };
  case VKC_DOWN:
    return Command{ Type::Slower };
  default:
    return std::nullopt;
  }
}

Controls::Controls( std::vector<AnimationPlayer> players, std::vector<std::shared_ptr<const AnimationClip>> clips )
  : m_players( std::move( players ) ), m_clips( std::move( clips ) )
{
}

std::optional<Controls> Controls::Create( std::shared_ptr<const Skeleton> skeleton,
                                          std::vector<std::shared_ptr<const AnimationClip>> clips )
{
  if ( clips.empty() )
  {
    return std::nullopt;
  }
  std::vector<AnimationPlayer> players;
  for ( std::size_t doll = 0; doll < DollCount; ++doll )
  {
    auto player = AnimationPlayer::Create( skeleton );
    if ( !player || !player->Queue( doll == 0 ? clips.front() : clips.back(), AnimationPlayer::Forever ) )
    {
      return std::nullopt;
    }
    players.push_back( std::move( *player ) );
  }
  return Controls( std::move( players ), std::move( clips ) );
}

void Controls::Apply( const Command& command )
{
  AnimationPlayer& player = m_players[m_selected];
  const auto& queue = player.GetQueue();
  switch ( command.type )
  {
  case Command::Type::QueueClip:
    if ( command.clip < ( std::min )( m_clips.size(), MaxNumberedClips ) )
    {
      player.Queue( m_clips[command.clip] );
    }
    break;
  case Command::Type::Skip:
    player.Skip();
    break;
  case Command::Type::RemoveLast:
    if ( !queue.empty() )
    {
      player.Remove( queue.back().id );
    }
    break;
  case Command::Type::ToggleRepeat:
    if ( !queue.empty() )
    {
      player.SetPlays( queue.front().id,
                       queue.front().plays == AnimationPlayer::Forever ? 1 : AnimationPlayer::Forever );
    }
    break;
  case Command::Type::Clear:
    player.Clear();
    break;
  case Command::Type::TogglePause:
    player.GetState() == PlaybackState::Paused ? player.Resume() : player.Pause();
    break;
  case Command::Type::Faster:
    player.SetSpeed( ( std::min )( player.GetSpeed() + SpeedStep, MaxSpeed ) );
    break;
  case Command::Type::Slower:
    player.SetSpeed( ( std::max )( player.GetSpeed() - SpeedStep, SpeedStep ) );
    break;
  case Command::Type::SelectNextDoll:
    m_selected = ( m_selected + 1 ) % m_players.size();
    break;
  }
}

void Controls::Advance( float seconds )
{
  for ( AnimationPlayer& player : m_players )
  {
    player.Advance( seconds );
  }
}

std::size_t Controls::GetSelected() const { return m_selected; }

const AnimationPlayer& Controls::GetPlayer( std::size_t doll ) const { return m_players.at( doll ); }

std::vector<std::string> Controls::Describe( std::size_t doll ) const
{
  const AnimationPlayer& player = m_players.at( doll );
  const auto& queue = player.GetQueue();

  std::vector<std::string> lines;
  lines.push_back( Format( "%s Doll %zu", doll == m_selected ? ">" : " ", doll + 1 ) );
  lines.push_back( Format( "%s  speed %.2fx", Name( player.GetState() ), player.GetSpeed() ) );
  if ( queue.empty() )
  {
    lines.push_back( "no clip" );
    lines.push_back( "next: -" );
    return lines;
  }

  const AnimationClip& clip = *queue.front().clip;
  lines.push_back( Format( "%s %.2f/%.2fs %s", clip.GetName().c_str(), player.GetTime(), clip.GetDuration(),
                           Plays( queue.front() ).c_str() ) );
  std::string next = "next:";
  for ( std::size_t i = 1; i < queue.size() && i <= MaxListedEntries; ++i )
  {
    next += " " + queue[i].clip->GetName() + " " + Plays( queue[i] );
  }
  if ( queue.size() > MaxListedEntries + 1 )
  {
    next += " +" + std::to_string( queue.size() - MaxListedEntries - 1 );
  }
  lines.push_back( queue.size() > 1 ? next : "next: -" );
  return lines;
}

std::vector<std::string> Controls::Help() const
{
  std::string clips;
  for ( std::size_t i = 0; i < m_clips.size() && i < MaxNumberedClips; ++i )
  {
    clips += std::to_string( i + 1 ) + " queue " + m_clips[i]->GetName() + "   ";
  }
  return { clips + "Tab other doll   N skip   R repeat",
           "Backspace remove last   C clear   Space pause   Up/Down speed" };
}

} // namespace Nebulae::BetaAnimatedMesh
