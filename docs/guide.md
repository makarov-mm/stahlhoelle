# Verhängnis guide

A first-person game in C++ and Vulkan. The station has lost power. Start at the water intake, restore fifty rooms on three levels and deliver two cores into the docking sockets with the magnetic crane.

![The turbine hall in Live RT mode](screenshots/preview.png)

## Route

![Map of all 50 rooms and the required returns](station-atlas.png)

The main deck links halls 01–18. At hubs 04, 07, 12 and 16, first restore the local mechanism. The side doors then open. One stair gallery leads up and the other leads down. In each branch, solve the puzzle in the gallery and in the distribution hall, then visit its two dead-end rooms in any order. Both branches of one fork can be done in any order. Return to the central hub to continue along the main route.

| Room | Task |
|---|---|
| Turbine hall | Find the relays on the opposite galleries and start the pump. Read the plates to work out which relay prepares the line for ignition. |
| Pressure station | Bring the pressure to the right mark with two valves. Watch the gauge reading in the interface. |
| Optics lab | Use consoles M1 and M2 to aim the beam into the cut crystal. Press E at the CRYSTAL console to turn the mount until the outgoing beam hits the round RX receiver. A pale stripe inside the glass shows the path between the facets, and a dot on the measuring screen shows where the beam lands. |
| Induction hall | Power all three coils. One switch changes the state of several coils. |
| Comms bridge | Match the channel to the beacon and send the signal to open the gate into the cryo bay. |
| Cryo bay | Leave four litres in tank A. The FILL A console fills the five-litre A, A TO B pours from A into the three-litre B until it is full, DRAIN B empties B. |
| Resonance chamber | Press E at the LATCH console when the pulse of the active ring lines up with the gold mark at the top. Each next ring turns the pulse faster. After a miss, the rings already caught stay in sync. |
| Orbital dock | Find the trajectory diagram by the window and step on the tiles in the indicated order, starting from the gold star. The star map opens the way into the mechanical wing. |
| Cargo deck · Load Cell | Push two containers onto two separate marks and wait until both stop. |
| Shot bunker · Shot Silo | Open the outlet, let at least five steel balls roll down the sloping chute and close the shutter. |
| Ballistic range · Arc Court | Take one of the three balls and throw it into the glowing ring at the top. |
| Wind tunnel · Wind Tunnel | Switch on the fan and turn the guide so that the flow drives the ball into the collector. |
| Weigh house · Weigh House | Carry both loads onto the spring platform. The gate unlocks when it sinks under their weight. |
| Tidal chamber · Tidal Well | Hold the float at the gold mark. The console cycles through filling, holding the level, draining and holding again. |
| Bell foundry · Bell Foundry | Swing the pendulum with several pulses. Give the next push near the centre, when the weight is returning to the right. |
| Spring span · Spring Span | The platforms laid out like steps sink under your feet. Cross them with jumps from the bottom up. |
| Impact line · Impact Line | Throw the light ball along the track. It must pass its impulse to the amber ball and roll it onto the mark. |
| Polar crane · Polar Crane | The LIFT console switches the magnet on, TRAVEL moves the carriage along the guide, TRACK selects the cross row. Place both cores in different sockets to start the finale. |

A red indicator means that the gate is locked. After the puzzle is solved it turns green on both sides. Come closer and the leaf rises into the ceiling. When you step away it lowers again. You can go back through an unlocked gate. In the lab you can go on with the experiments after the unlock. The RX indicator shows the current beam hit, and the gate remembers a successful setting.

[Smooth rotation of the crystal in Live RT](screenshots/crystal.png)

![The mechanical wing of the station](screenshots/workshops.png)

![Water, the optics bench, the induction coils and the view from the bridge](screenshots/rooms.png)

## Solutions of the side circuits

### Hub 04 · Induction hall

| Hall | Level | Mechanism and solution |
|---|---|---|
| 19 · Dynamo brake | +1 | Wind four turns with the CRANK handle and brake. |
| 20 · Spectral mixer | +1 | Make cyan from the green and blue channels. Take the turquoise filter marked CYAN for the zenith observatory. |
| 21 · Differential | +1 | Turn the drive shaft three times, engage the gear, make two more turns and close the clutch. |
| 22 · Zenith reader | +1 | Hold the filter from the mixer between the two green emitters until the instrument switches on. On the first beat mark WEST, on the third EAST. Confirm the zenith on the balcony. |
| 23 · Salt separator | −1 | Take two portions of brine and evaporate them. Drain the remainder. If there are not two crystals, draining clears the apparatus. By the bottom landing of the stairs there is a freight lift to the pump of deck 00. On the platform, E sends it to the other floor. The buttons at the landings call it to you. |
| 24 · Echo vault | −1 | Step on SEND, remember the beat and step on RECEIVE on the same beat of the next cycle. Take the brass impeller by the PUMP SPARES plate and return to the freight lift in the salt separator. You can put the load on the platform. Upstairs take it and press E at the IMPELLER socket. The indicator beside the pump shows the water level in the dock. |
| 25 · Relay loom | −1 | Fold the pairs AB and BC so that the outer contacts stay closed. The pump on deck 00 fills the dock and raises the pontoon to the landing. Climb the steps, cross the pontoon into the service passage and switch on BYPASS. From the empty dock you can climb out by the steps along the glass wall. |
| 26 · Bellows loft | −1 | Open the inlet, make three strokes of the bellows, close the inlet and switch on the upper forge. |

### Hub 07 · Resonance chamber

| Hall | Level | Mechanism and solution |
|---|---|---|
| 27 · Binary index | +1 | Dial six using bits 2 and 4. |
| 28 · Clock escapement | +1 | Wind the mechanism by three teeth and release it on the first beat. |
| 29 · Cryostat | +1 | Fill the sample with two portions, freeze it and open the catch. |
| 30 · Lens tower | +1 | Set the aperture to 2 and the focus to 3. Release the shutter on the balcony. |
| 31 · Air manifold | −1 | Stop the leak and raise the pressure to three to open the emitter shutter. Enter the gallery 00 MIRRORS. The first mirror turns horizontally, the second tilts over the opening. When the light reaches the lower prism, go down the stairs to B1 PRISM and turn the crystal to direct the beam into RX. On the sloping facet inside the prism the beam turns through 90° by total internal reflection. The receiver raises the leaf of the Siphon hall. After the first stable hit the route stays unlocked and the optics can be adjusted again. |
| 32 · Siphon | −1 | Build up a head of 3, let the liquid through the siphon and open the drain. Beside the central passage stand 4 kg and 2 kg weights for the track scale. |
| 33 · Track scale | −1 | Bring the weights from the siphon hall. Lower 4 kg onto the left platform and 2 kg onto the right. When the loads have settled and the scale shows 4 and 2, press CERTIFY. |
| 34 · Kiln gallery | −1 | Two firing cycles, then quenching and inspection at the upper post. |

### Hub 12 · Wind tunnel

| Hall | Level | Mechanism and solution |
|---|---|---|
| 35 · Polarizer | +1 | Keep axis B a quarter turn ahead of axis A and run the analysis. |
| 36 · Ratchet | +1 | Advance four teeth, alternating the left and the right pawl. |
| 37 · Lens memory | +1 | Watch the full cycle of the three lamps and repeat it on the consoles. |
| 38 · Vacuum lock | +1 | Close the inner leaf, climb to the vacuum pump and pump out three units. Go down to the outer leaf. |
| 39 · Sediment press | −1 | Lay and press each of the three layers separately, then push out the filter pellet. Go down to B1 PUMP and start the pump. At the landing 00 SIGHT look through the opening at the mirror and the RX scale. The upper HOLD valve keeps the water level. Align the reflected spot with the round receiver and let the pontoon settle to open the Carrier wave gate. If you stopped too early or too late, press E again. At the limit mark the overflow reverses by itself. In a hall you have already passed, Backspace drains the pool so that you can adjust again. The gate stays unlocked. |
| 40 · Carrier wave | −1 | The low frequency also shifts the high one by two divisions. Get 3 and 4 and switch on the mixer. |
| 41 · Flux inverter | −1 | Charge the negative pole, switch the polarity and bring the charge to +2. |
| 42 · Aerial mast | −1 | Extend two sections, earth the mast and send the signal from the balcony. |

### Hub 16 · Spring span

| Hall | Level | Mechanism and solution |
|---|---|---|
| 43 · Orrery | +1 | Bring both satellites together at division 1 after overtaking. To the first coincidence going forward takes 16 steps. The short route is three steps forward and two back. Press TRANSIT. |
| 44 · Footfall cipher | +1 | Step on the outer tile, twice on the inner one and again on the outer. The violet capsule in this hall is meant for the chromatograph. |
| 45 · Gas chromatograph | +1 | Bring the violet capsule from the Footfall Cipher hall. Throw it or drop it over the amber receiver so that it crosses the frame from top to bottom. Then let two light fractions and one heavy one through. |
| 46 · Beacon lens | +1 | Open the shutter on the second beat, climb up and remove the plate on the fourth. |
| 47 · Loom tension | −1 | Set the warp tension to 3 and make three passes of the weft. |
| 48 · Capillary rack | −1 | Feed three portions into the first tube. Pour two into the second and one from the second into the third. When the reservoir is empty, FEED returns a portion from the third tube to the first, so an overpour can be put right on the spot. |
| 49 · Tidal abacus | −1 | Step three times on +3 and twice on −1. Confirm the weight 7. |
| 50 · Flight recorder | −1 | The words are stored in the logs of the restored instruments of halls 47, 48 and 49. Enter them one after another. For each, set two registers below and climb to ARCHIVE. The register pairs are 1/2, 2/0 and 3/1. |

## Running and controls

Open `bin\Release\Verhaengnis.exe`. The `bin\Release\shaders` folder must be next to it. A finished build needs Windows x64, a Vulkan 1.3 driver and a graphics card that supports `VK_KHR_ray_tracing_pipeline` and `VK_KHR_acceleration_structure`. The Vulkan SDK is needed to build from source.

Progress is saved in `%LOCALAPPDATA%\Verhaengnis\station.sav`. If the main file is damaged the game tries the previous copy `station.sav.bak`. At the hubs, the four upper and four lower lamps next to the straight gate show the restored rooms. In the rhythm halls the beat is shown on four indicators and heard as a short click with an accent on the first beat.

At start-up the game renders a 1920 × 1080 frame of physical pixels. To record, choose game capture or capture of the client area of the Verhängnis window. If you resize the window by hand, the frame resolution changes with it.

| Keys | Action |
|---|---|
| M | Switch the ambience and the sound effects on or off |
| W / S on a vertical ladder | At the bottom walk to the rung, at the top walk to the edge above the ladder. Keep moving or press the opposite key to go back. You can stop on a rung and look around |
| E at a lift platform | Raise or lower the platform |
| Click on the window | Capture the mouse |
| WASD, mouse | Walk and look around |
| Shift, Space | Run, jump |
| E next to a console | Press the button, turn the mirror or the crystal, or switch the instrument |
| F | Pick up the object under the crosshair or release it |
| Left button with an object in hand | Throw the object in the direction of view |
| Backspace | Return local and carried objects to the rooms where they appeared and reset the local mechanism. Open gates are kept |
| Left button on water | Make a wave at the point under the crosshair in Live RT |
| F1 / F3 | Controls and the detailed instrument hint / hide the interface |
| F2 | Switch between Live RT and Path Trace |
| E on the final screen | Go on exploring the station you have completed |
| R | Confirm a new game and the replacement of the save |
| Esc | Release the mouse. With the mouse free, closes the window |

You can jump into the channel from the footbridge. The character slows down in water and leaves waves. At both ends of the hall there are stairs for getting out onto the galleries.

## Rendering and motion

- In **Live RT** hardware rays compute visibility, shadows, reflections and refraction. For direct light the shader picks the three most noticeable sources at the point from the active ones. For water and glass the share of reflected light changes with the viewing angle, and the tint of the transmitted light depends on the distance travelled inside the material.
- **Path Trace** adds diffuse inter-reflections. A still camera accumulates one sample per pixel per frame. Water and the turbine freeze in this mode. Walking, console control and gate motion keep working and reset the accumulation when the view or the scene changes.
- The lamps are grouped by room. The top-level acceleration structure holds only the geometry of the current room and its immediate neighbours. When you pass through a gate the instance list and the range of active lamps change. The bottom-level acceleration structures stay in memory. Far from the water intake, the wave computation and the turbine update are suspended.
- The water surface is simulated on a 144 × 416 grid at 60 Hz. A nine-point scheme takes in the direct and diagonal neighbours, and the interpolation of slopes smooths the reflections between cells. Waves are caused by the pump, footsteps in the water and mouse clicks. The caustic on the bottom is computed procedurally.
- The Promzona contact solver computes the collisions of round bodies and rotated crates, friction and the transfer of impulse in the horizontal plane. In the current room a separate vertical step computes falling, bounces, supports and buoyancy. In the neighbouring rooms the last positions of the objects are shown.
- The character physics runs at 120 Hz. The camera passes smoothly over the drop of each step. Between physics steps its position is interpolated.
- The mirrors turn in 0.26 seconds, the crystal in 0.32. At every movement the path is recomputed from the actual angles of the facets. The gate remembers a hit when the mount has stopped.
- In the cryo bay a volumetric vapour spreads over the floor. In the resonance chamber the pulse travels along a circle. Its position determines the moment of capture. The panorama of the dock combines the stars, the atmospheric arc and moving ribbons of aurora. In Path Trace the aurora and the vapour freeze for accumulation, while the active resonator keeps counting its phase.
- ACES tone compression and glow are applied before the interface is drawn. In PT the spatial filter takes the normals and the depth into account.

In the side halls the cloth is fixed by its upper edge. Wind deflects the fabric, and length constraints hold its threads. In the orrery two moons move on different orbits, the spectral mixer colours the light in the room, and in the siphon hall and the capillary rack the liquid level is visible. Emitters raise suspended particles, and faulty lamps change the lighting of the nearest surfaces. A real-time synthesiser mixes the background music, footsteps, impacts, splashes and the sounds of the mechanisms.

## Building

Open `Verhaengnis.slnx` in Visual Studio 2026 with the C++ desktop development workload for Windows, the v145 toolset and the Windows SDK. The installed Vulkan SDK must set `VULKAN_SDK`. Choose **Release | x64** and press **F5**. The build compiles and validates six shaders. By default the output goes to `bin\Release`.

| File | What to change |
|---|---|
| `src/Decks.cpp`, `src/DeckScene.inl` | The graph of the side rooms, the mechanisms, instruments, stairs and lifts |
| `src/Sound.cpp` | Stereo synthesis and sound output through Windows |
| `src/Scene.cpp` | Room architecture, props, materials, lamps, collisions, cloth and ripples on the water |
| `src/Station.cpp`, `src/Station.h` | The rules of the puzzles, the consoles and the gate drives |
| `src/Workshop.cpp`, `src/ContactWorld.cpp` | Body dynamics, buoyancy, springs and the physical conditions for opening gates |
| `src/WorkshopScene.inl` | The geometry of the mechanisms, tanks and service galleries |
| `src/Optics.cpp` | The cut of the crystal, ray intersections, refraction on entry and exit, and total internal reflection |
| `src/Player.cpp`, `src/main.cpp` | Movement, interaction and simulation time |
| `src/Renderer.cpp` | Selection of instances by room, BLAS/TLAS, compute passes and frame output |
| `shaders/raygen.rgen`, `shaders/surfaces.glsl` | Light, glass, mirrors and water |
| `shaders/water.comp`, `shaders/display.comp`, `shaders/hud.glsl` | Waves, post-processing and the interface |

To save a frame from the starting point and exit the application, run the following command from the project folder.

```powershell
.\bin\Release\Verhaengnis.exe --capture intake.bmp --pt --frames 192 --clean
```

The snapshot format is a 32-bit BMP. Without `--pt` Live RT is captured, and the `--clean` parameter hides the interface. To check Vulkan, set `VERHAENGNIS_VALIDATE=1` and run the application with the Khronos Validation layer installed.

## Origins

- `promzona` — the native contact solver, the spatial grid and the accumulation of contact impulses.
- `makarov-physics2` (Physics Suite) — the models of buoyancy, fluid drag and spring grip, adapted for a three-dimensional station.
- `vulkan-raytracing` — the Vulkan and Win32 foundation, the structure of the RT pipeline, geometry loading and the shader binding table.
- `vulkan-rt-vs-pt-editor` — sampling of diffuse bounce directions and tone compression.
- `vulkan-water` — the original wave scheme and surface optics. The water demonstration is based on Evan Wallace's WebGL Water.
- `vulkan-raytracing-ext` — the weights of the spatial filter from `atrous.comp`, adapted for a single pass.

`LICENSE` contains the copyright notices for the Vulkan samples and the Promzona contact solver. The geometry of the station and its markings are generated by code.
