# go

status: not supported yet.

go/* packages work on go source/ast/types and are not part of compiled program runtime support.

this directory is kept in the std runtime tree to track package coverage honestly. adding a fake or shallow stub here would be bullshit, so only real support should land in this spot when it becomes feasible under the project constraints (c++17, no external deps, go-compatible behavior for supported cases).
