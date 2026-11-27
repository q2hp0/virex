# database

status: not supported yet.

database drivers and database/sql need interfaces, drivers, and real backends that are out of scope here.

this directory is kept in the std runtime tree to track package coverage honestly. adding a fake or shallow stub here would be bullshit, so only real support should land in this spot when it becomes feasible under the project constraints (c++17, no external deps, go-compatible behavior for supported cases).
