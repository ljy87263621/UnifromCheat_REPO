# Offline Fixture Policy

Do not commit or package third-party game binaries here.

The release gate uses synthetic resolver tests, generated manifest checks, CTest integration tests, and saved live verification records. If a local `lib_burst_generated.dll` fixture is supplied by the developer, it should stay outside git and outside release archives.
