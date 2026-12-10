#ifndef NEBULAE_BETA_STATESTACK_STATESTACK_H_
#define NEBULAE_BETA_STATESTACK_STATESTACK_H_

#include <Nebulae/Beta/Application/Application.h>
#include <Nebulae/Common/Common.h>

namespace Nebulae
{

class State;

class StateStack : public Application
///
/// An implementation of a modified FiniteStateMachine pattern in which it is possible to
/// push and pop states onto a stack.  Useful for when we wish to be able to enter a new
/// state while preserving the status of the current state and return to it once we are
/// finished with the new state.
///
{
private:
  std::list<State*> m_States; ///< List of state objects currently associated with the Stack.  'Top' State is active.

public:
  /** \name Structors */ ///@{
  StateStack();
  ~StateStack() override;
  //@}

  /** \name Accessors */ ///@{
  State* GetCurrentState();
  State* FindState( const char* stateName ) const;
  //@}

  /** \name Mutators */ ///@{
  void Destroy() override;
  void Clear();
  void PushState( State* newstate );
  void PopState();

  void ProcessSimulation( uint64 iTimeElapsed ) override;
  void ProcessFrame( uint64 elapsed ) override;
  //@}

private:
  /** \name Mutators */ ///@{
  void Update( float fTimeElapsed );
  void Render() const;
  //@}

}; // StateStack

} // namespace Nebulae

#endif // NEBULAE_BETA_STATESTACK_STATESTACK_H_