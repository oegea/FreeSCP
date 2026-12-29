# Development

## Build

macOS (Xcode command line tools and Homebrew):

```sh
brew install qt cmake ninja nasm autoconf automake libtool pkg-config openssl
cmake -S native -B native/build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build native/build
open native/build/ui-qt/winscp-qt.app
```

Linux (Ubuntu 22.04, Debian 12 or newer):

```sh
native/scripts/deps-linux.sh
native/scripts/build-linux.sh Release
native/build-linux/ui-qt/winscp-qt
```

The oldest Qt in use is 6.2 (Ubuntu 22.04): something newer compiles on your Mac and fails in CI.

WinSCP's Windows build (`build.bat`) needs C++Builder and is only a reference here.

## Test

```sh
ctest --test-dir native/build
```

and the suites against real servers: [testing.md](testing.md).

## Debug

- Read [LEARNINGS](porting/LEARNINGS.md) first when something in the engine behaves strangely.
- The diagnostics log is in the menu *Options*; `WINSCP_SESSIONLOG=1` records the protocol.
- `native/build/harness/winscp-harness <host> <port> <user> <password>` runs the engine without the interface, and
  `native/build/ui-qt/freescp-bridge-cli` the bridge.
- `WINSCP_UITEST="command;command"` drives the application; the commands are in `main.cpp` (`uiCmd`).
  `WINSCP_SETTINGS_ORG=<name>` and `WINSCP_INI=<file>` keep such a run away from your own settings.
- ThreadSanitizer: a separate build directory with `-DCMAKE_CXX_FLAGS=-fsanitize=thread`, and the same for C.
