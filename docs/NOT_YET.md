# EH3D-NODE-PNP-HEAD: not yet

Good ideas that are not in the current version. Writing them here keeps anybody from implementing them early or twice.

| Idea | Why not yet | Revisit when |
|---|---|---|
| The machine part of the firmware for the board | The logic and the layer over the pins (`core/head_firmware.hpp`: the words of the network, the outputs with a read-back, the line of the lifted nozzles and the reading of the sensors with the middle value) run on a computer with simulated pins; the panel and network parts of the shared base are in `main/` (`FIRMWARE.md`); the machine part is not | the first board is chosen |
| Drivers for the pump, the valves and the sensors | They need the real parts on a bench to be tuned | a bench with one nozzle is there |
| Drivers for the Z and rotation motors with homing without end stops on a real board | The driver of an axis with its stall homing runs on simulated pins (`core/head_axes.hpp`); it needs the motors, the UART of the driver and the settings file and the network do not know it | the motors are chosen |
| The camera and the ring of light that look at the part | They belong to the camera node of the head | that node has a profile for a head |
| A route of the network for the check at the start, and the use of the actuator and dispenser routes by the server and the clients | The routes for the generic actuators and the dispenser are in the node (`POST /api/actuator`, `/api/dispenser/*`); the check at the start has none, and the contract of the server and the clients must agree before they use any | the server asks for them |
| End stops in the check at the start | The head has no end stop yet | the axes have switches |
| A paste dispenser on a machine | The decision about paste is open; a generic profile for a simulated dispenser exists (`core/head_dispenser.hpp`, off until `dispenser_actuator` names a pump), with routes in the node but none in the server or the clients, and no dispenser tried | the decision is taken and a dispenser is on a bench |
| A nozzle changer and the sensors of the rack on a real board | The rack with its presence sensors and the state of the changer run on simulated pins (`core/head_axes.hpp`); the motion of the changer and the real sensors need the changer, and the network does not show them yet | a changer is there |
