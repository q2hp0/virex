# statemachine

pure-virex finite state machines stored as a transition map. import with
`--include stdlib/statemachine/src` and `import "statemachine.vx";`.

a machine holds the current state, a transition map and the full state history.
`sm_add` and `sm_send` mutate the machine through its reference.

## functions

- `sm_new(initial)` builds a machine in its initial state.
- `sm_add(machine, from, event, to)` adds one transition.
- `sm_send(machine, event)` follows a transition and returns `1`, or returns
  `0` when the event is not valid in the current state.
- `sm_state(machine)` returns the current state.
- `sm_history(machine)` returns a fresh copy of the visited states.
- `sm_can(machine, event)` checks a transition without taking it.
- `sm_reset(machine)` returns to the first state and clears the history.

## limits

transition keys join the state and event with `|`, so keep that character out
of state and event names. there are no guard conditions or entry actions.
