# syscall

this package is supported by the compiler, but its runtime implementation currently lives in the core runtime headers (`compiler/runtime/gocpp*.hpp`) instead of this directory.

this folder is kept as part of the organized std runtime tree so future refactors can move package-specific code here without mixing concerns. no duplicate implementation is added in this spot to avoid breaking behavior.

status: implemented elsewhere, directory reserved for clean modular organization.
