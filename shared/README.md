# Shared Definitions

Header files shared between MCU firmware (`small-node/`) and SBC
software (`large-node/`).

## Files

| Header | Purpose |
|--------|---------|
| `include/bac/csp_ports.h` | CSP port number assignments |
| `include/bac/node_ids.h`  | CSP node address allocations |
| `include/bac/msg_defs.h`  | Common message structures (packed, fixed-width) |
| `include/bac/i2c_addrs.h` | Carrier I2C device addresses |

## Usage

Both build systems add `shared/include/` to their include path so that
application code on either side can use:

```c
#include <bac/csp_ports.h>
#include <bac/node_ids.h>
#include <bac/msg_defs.h>
```

Changing a port number or message layout here automatically propagates to
both MCU and SBC at the next build.
