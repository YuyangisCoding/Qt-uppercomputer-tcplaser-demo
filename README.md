# Qt TCP Motion Demo

Two separate Qt 6 desktop applications communicate over TCP:

```text
controller_app
    |
    | newline-delimited TCP protocol
    v
hardware_simulator
    |
    +-- animated linear stage
    +-- homing
    +-- absolute movement
    +-- stop
    +-- alarm
    +-- emergency-stop simulation
```

The project is intended for interview preparation and learning. It does
not control a real laser and is not safety-rated.

## What each app represents

### `controller_app`

This is the **上位机 / upper-computer application**:

- connects to the downstream controller;
- sends `HOME`, `MOVE`, `STOP`, `RESET`, and `STATUS`;
- displays machine state and position;
- logs every TCP message.

### `hardware_simulator`

This represents a laser or motion controller:

- listens on TCP port `5555`;
- validates commands;
- performs an animated movement;
- emits status and completion events;
- can inject alarms and an emergency-stop state.

## Requirements

- Qt 6 with `Widgets` and `Network`
- CMake 3.21+
- C++17 compiler
- CLion or Qt Creator

No physical hardware is required.

## CLion configuration on macOS

Use the normal System macOS toolchain.

In:

```text
Settings
-> Build, Execution, Deployment
-> CMake
```

set the CMake option to your Qt installation prefix.

Apple Silicon Homebrew:

```text
-DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt
```

Intel Homebrew:

```text
-DCMAKE_PREFIX_PATH=/usr/local/opt/qt
```

Then:

```text
Tools -> CMake -> Reset Cache and Reload Project
```

## Build

Build both targets:

```text
hardware_simulator
controller_app
```

Terminal equivalent:

```bash
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" \
  -DCMAKE_BUILD_TYPE=Debug

cmake --build build -j
```

## Run: step by step

### 1. Start simulated hardware

Run:

```text
hardware_simulator
```

It automatically starts a TCP server on:

```text
0.0.0.0:5555
```

You should see:

- a horizontal rail;
- a blue X-stage carriage;
- a green HOME marker;
- a dashed target marker.

### 2. Start the upper-computer controller

Run:

```text
controller_app
```

Keep:

```text
Host: 127.0.0.1
Port: 5555
```

Press **Connect**.

Both apps should log the TCP connection.

### 3. Try Move before Home

In the controller:

```text
Target: 100 mm
Speed: 80 mm/s
```

Press **Move**.

Expected response:

```text
ERROR code=NOT_HOMED message=home_axis_first
```

This proves that the simulated hardware validates commands instead of
blindly trusting the GUI.

### 4. Home

Press **Home**.

Watch the hardware carriage animate toward `0 mm`.

Expected protocol:

```text
controller -> HOME
hardware   -> ACK HOME
hardware   -> STATUS ... homing=1 ...
hardware   -> EVENT HOMED
```

### 5. Move

Set:

```text
Target: 350 mm
Speed: 100 mm/s
```

Press **Move**.

Watch the hardware app animate the carriage while the controller receives
status updates.

### 6. Stop

Start a long movement and press **Stop** before it finishes.

Expected:

```text
controller -> STOP
hardware   -> ACK STOP
```

The carriage remains at its current position.

### 7. Inject an alarm

In the hardware simulator, press **Inject alarm**.

The simulated controller:

- stops motion;
- invalidates homing;
- sends `EVENT ALARM 1`;
- rejects new movement commands.

In the upper-computer app press **Reset alarm**, then Home again.

### 8. Test emergency stop

In the hardware simulator, press **Activate E-stop**.

This is deliberately a hardware-side control. The controller application
cannot remotely clear it.

Release it in the simulator, then Home again.

## TCP protocol

Messages are UTF-8 text terminated by `\n`.

### Controller to hardware

```text
HELLO CONTROLLER_APP 1
HOME
MOVE <target_mm> <speed_mm_s>
STOP
RESET
STATUS
```

Examples:

```text
MOVE 100.0 80.0
MOVE 450.0 150.0
```

### Hardware to controller

```text
WELCOME HARDWARE_SIM 1
ACK HOME
ACK MOVE target_mm=100.0 speed_mm_s=80.0
ACK STOP
ACK RESET

STATUS homed=1 moving=1 homing=0 estop=0 alarm=0 \
position_mm=42.0 target_mm=100.0 speed_mm_s=80.0

EVENT HOMED
EVENT MOVE_DONE position_mm=100.0
EVENT ALARM 1
EVENT ESTOP 1

ERROR code=NOT_HOMED message=home_axis_first
```

## Why the receive buffer matters

TCP transports a byte stream. It does not preserve application-message
boundaries.

This is unsafe:

```cpp
const QByteArray data = socket.readAll();
// Wrong assumption: data contains exactly one complete message.
```

Both applications instead use:

```cpp
receiveBuffer.append(socket.readAll());
const auto lines =
    LineProtocol::takeCompleteLines(receiveBuffer);
```

The buffer handles:

- one message split across several network reads;
- several messages arriving in one network read;
- an incomplete final message retained until more bytes arrive.

## Source-code reading order

1. `shared/LineProtocol.hpp`
   - message framing and receive buffering

2. `controller/ControllerWindow.cpp`
   - `connectToHardware()`
   - `sendCommand()`
   - `processIncomingData()`
   - `updateStatusFromMessage()`

3. `hardware_simulator/HardwareSimulatorWindow.cpp`
   - `startServer()`
   - `acceptClient()`
   - `processCommand()`
   - `updateMotion()`

4. `hardware_simulator/StageView.cpp`
   - simple painted hardware animation

## Architecture

```text
ControllerWindow
    |
    | QTcpSocket
    v
newline protocol
    |
    | TCP localhost:5555
    v
QTcpServer / QTcpSocket
    |
    v
HardwareSimulatorWindow
    |
    +-- command validation
    +-- machine state
    +-- QTimer motion simulation
    +-- StageView animation
```

A production replacement could be:

```text
Qt/MFC upper-computer app
    |
    | TCP
    v
real laser controller or PLC
    |
    v
laser source, motion axes, sensors, safety hardware
```

## Interview demonstration script

In about four minutes:

1. Show the two independent processes.
2. Connect over `127.0.0.1:5555`.
3. Demonstrate Move being rejected before Home.
4. Home and watch the animation.
5. Move to `350 mm` and show live status packets.
6. Stop during motion.
7. Inject an alarm in the hardware process.
8. Explain newline framing and the persistent receive buffer.

Suggested explanation:

> I separated the upper-computer application from the downstream hardware
> controller. They are two independent Qt processes communicating through
> a documented TCP protocol. The hardware simulator owns movement rules and
> state validation, while the upper-computer sends high-level commands and
> displays status. The simulator can later be replaced by a real controller
> without rewriting the GUI workflow.

## Important limitations

- The animation is not a physics model.
- `QTimer` is not a hard real-time motion loop.
- The E-stop button is educational, not safety-rated.
- A real laser requires vendor SDK/protocol integration, drivers,
  interlocks, risk assessment, and hardware validation.
