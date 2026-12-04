# Troubleshooting

This page collects the problems we actually ran into, and their fixes.
Each issue gets its own section: symptom, cause, fix. New issues are added
as they are found.

## `docs` build on Windows ends with MSB8066 "code -1" although Sphinx succeeded

### Symptom

Building the documentation site finishes with Sphinx reporting success,
then MSBuild fails the build with `error MSB8066 ... Code -1` and the
build command returns a non-zero exit code.

### Cause

MSBuild scans the output of custom build steps for lines that *look like*
compiler errors (`... : error: ...`), and fails the step even when every
command exited with code 0. The `-1` is not any command's exit code:
it is MSBuild's own "errors were detected in the output" verdict. So the
MSB8066 message itself carries no diagnosis — some *other* tool in the
pipeline printed a line containing `error:`.

(Historical example: Doxygen could not run Graphviz's `dot` because the
terminal session predated the Graphviz installation, and printed
`Problems running dot ... error:` for every diagram. That scenario is
gone since `HAVE_DOT = NO` and since CMake passes Sphinx the absolute
path to `dot`.)

### Fix

Re-run the docs commands by hand and grep their output for `error`:

```
cmake -E rm -rf docs/xml docs/api docs/_build
doxygen docs/Doxyfile
.venv/Scripts/python.exe -m sphinx -M html docs docs/_build   # Linux: .venv/bin/python
```

Whatever printed the `error:` line is the real problem to fix.

## `cmake` is not recognized in PowerShell on Windows

### Symptom

Running any CMake command in a regular terminal fails with:

```
cmake : Le terme « cmake » n'est pas reconnu comme nom d'applet de commande...
```

or, in English:

```
'cmake' is not recognized as an internal or external command
```

### Cause

CMake *is* installed: the Visual Studio C++ workload ships with its own copy,
next to the MSVC toolchain. But that copy lives inside the Visual Studio
directory and is not added to the system `PATH`: it is only available in the
developer prompts that Visual Studio creates, where the whole toolchain
(compiler, CMake, MSBuild) is set up.

### Fix

Install a standalone CMake (recommended: it works from any terminal —
PowerShell, VS Code, ...):

```
winget install Kitware.CMake
```

then **close and reopen the terminal** so it picks up the new `PATH` —
already-running sessions won't see the new `cmake` command.

Alternatively, run the commands from the **x64 Native Tools Command Prompt
for VS** (Start menu, inside the "Visual Studio" folder), where the bundled
CMake is on `PATH`.

## A release binary does not start on Linux: `libpython3.12.so.1.0: cannot open shared object file`

### Symptom

`./r-type_server` or `./r-type_client` of the Linux archive stops at once with
`error while loading shared libraries: libpython3.12.so.1.0`.

### Cause

Both binaries embed Python (the server runs its game rules in Python, the client its terminal scripts), linked
against the Python runtime of Ubuntu 24.04. The archive does not hold it.

### Fix

```
sudo apt install libpython3.12 libasound2t64 libpulse0 libopus0
```

On another distribution, install its package of the Python 3.12 shared library, or build from the sources
(the build links the Python of the machine).

## `r-type_server.exe` opens nothing when launched without `--cli` on Windows

### Symptom

Double-clicking the server, or running it without `--cli`, shows no window, or opens the Microsoft Store.

### Cause

Without `--cli`, the server hands over to its admin panel, `utils/server_gui.py`, run by the `python` command of
the machine. Without a Python installed, Windows may answer `python` with its Store shortcut ("app execution alias")
instead of an error, so the server never falls back to its console.

### Fix

Run the server in a terminal with `--cli`:

```
r-type_server.exe --cli -p 4242
```

or install Python 3 from python.org (tkinter included) to get the panel.

## The scripted server or client freezes at startup on Windows

### Symptom

On Windows, `r-type_server` or `r-type_client` opens a white, unresponsive window; the
server still answers the first `Connect` with its `ConnectAck`, then no `EntitySpawn`
or `EntityUpdate` ever flows. The Linux binaries are fine.

### Cause

The process's first Python initialization happens in the constructor of the first
`ScriptSystem` — a game room on the server, `Core` on the client — through the
`std::call_once` of `ScriptSystem.cpp` (`py::initialize_interpreter()`). By then,
other threads are already running: the asio io and admin console threads on the
server, GLFW and the audio device on the client. CPython expects a single-threaded
process while it sets up the GIL, its thread states and its signal handlers; in that
context its Windows-specific init hangs forever. The scripted tests cannot catch it:
they initialize Python before any thread exists.

### Fix

Both `main.cpp` construct a throwaway `ScriptSystem warmup(...)` before any other
thread starts (`run()` on the server, before `Core` on the client): Python boots
while the process is still single-threaded, and every later `ScriptSystem` only
takes the GIL. Do not remove them. A white window that recovers after a moment is
only a slow start, not this deadlock: the frozen one never comes back.

