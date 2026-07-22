# Protocol notes

## Transport

- TCP
- UTF-8 text
- one logical message per line
- newline byte `\n` terminates a message

## State ownership

The hardware simulator owns:

- homing state;
- current position;
- target;
- movement;
- alarm;
- emergency-stop state.

The controller app treats received `STATUS` messages as the source of
truth.

## Acknowledgements versus completion

```text
ACK MOVE
```

means the command was accepted.

```text
EVENT MOVE_DONE
```

means the simulated action completed.

These are intentionally separate because real hardware commands are
asynchronous.

## Production improvements

A real protocol would usually add:

- request/correlation IDs;
- protocol version negotiation;
- command timeouts;
- heartbeat/watchdog;
- reconnect and state resynchronisation;
- bounded message size;
- authentication or isolated trusted network;
- binary framing or structured JSON/Protobuf where appropriate;
- explicit error codes and retry rules.
