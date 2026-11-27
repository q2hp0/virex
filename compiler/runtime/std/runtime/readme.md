# runtime

status: not supported yet.

runtime introspection (gc, stack, scheduler details) does not map to this c++ runtime model.

this directory is kept in the std runtime tree to track package coverage honestly. adding a fake or shallow stub here would be bullshit, so only real support should land in this spot when it becomes feasible under the project constraints (c++17, no external deps, go-compatible behavior for supported cases).
