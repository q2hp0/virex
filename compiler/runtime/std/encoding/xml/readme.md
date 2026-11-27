# encoding/xml

status: not supported yet.

xml encoding/decoding needs a full parser/serializer and reflection-like struct mapping that is not feasible right now.

this directory is kept in the std runtime tree to track package coverage honestly. adding a fake or shallow stub here would be bullshit, so only real support should land in this spot when it becomes feasible under the project constraints (c++17, no external deps, go-compatible behavior for supported cases).
