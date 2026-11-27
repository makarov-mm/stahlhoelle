#include "lettering.h"
const ivec2 Sector=ivec2(0,11); // INTAKE / 07
const ivec2 Annex=ivec2(3,13); // PRESSURE / B2
const ivec2 Optics=ivec2(7,11); // OPTICS / C3
const ivec2 Induction=ivec2(10,14); // INDUCTION / D4
const ivec2 Comms=ivec2(14,11); // UPLINK / E5
const ivec2 RT=ivec2(17,7); // LIVE RT
const ivec2 PT=ivec2(19,10); // PATH TRACE
const ivec2 Hint=ivec2(22,12); // F1  CONTROLS
const ivec2 Title=ivec2(25,8); // UNDERTOW
const ivec2 Move=ivec2(27,24); // WASD  MOVE    SHIFT  RUN
const ivec2 Mouse=ivec2(33,26); // CLICK  LOOK   ESC  RELEASE
const ivec2 Jump=ivec2(40,20); // SPACE  JUMP   E  USE
const ivec2 Water=ivec2(45,24); // CLICK WATER  SEND RIPPLE
const ivec2 Modes=ivec2(51,21); // F2  RT / PT   F3  HUD
const ivec2 Restart=ivec2(57,23); // R  RESTART    ESC  EXIT
const ivec2 Input=ivec2(63,12); // FIELD MANUAL
const ivec2 IntakeGoal=ivec2(66,17); // START THE TURBINE
const ivec2 IntakeRoute=ivec2(71,26); // START ORDER   B / A / PUMP
const ivec2 GoA=ivec2(78,33); // B ONLINE   NEXT A ON WEST GALLERY
const ivec2 GoPump=ivec2(87,32); // A AND B ONLINE   START EAST PUMP
const ivec2 PressureGoal=ivec2(95,16); // BALANCE PRESSURE
const ivec2 PressureTip=ivec2(99,35); // TARGET 4 BAR   /   VALVES +3 AND -2
const ivec2 OpticsGoal=ivec2(108,14); // ROUTE THE BEAM
const ivec2 OpticsTip=ivec2(112,28); // AIM M1 AND M2 AT THE CRYSTAL
const ivec2 GridGoal=ivec2(119,24); // ENERGISE ALL THREE COILS
const ivec2 GridTip=ivec2(125,37); // EACH SWITCH ALSO FLIPS ADJACENT COILS
const ivec2 RadioGoal=ivec2(135,18); // CONTACT THE BEACON
const ivec2 RadioTip=ivec2(140,38); // MATCH THE BEACON CHANNEL THEN TRANSMIT
const ivec2 Access=ivec2(150,17); // BULKHEAD UNLOCKED
const ivec2 Approach=ivec2(155,36); // GREEN INTERLOCK  /  APPROACH TO OPEN
const ivec2 Done=ivec2(164,18); // UPLINK ESTABLISHED
const ivec2 Finish=ivec2(169,24); // STATION NETWORK RESTORED
const ivec2 Retry=ivec2(175,29); // SEQUENCE RESET   B / A / PUMP
const ivec2 Range=ivec2(183,35); // LIMIT REACHED   TRY THE OTHER VALVE
const ivec2 Mismatch=ivec2(192,37); // NO CARRIER   CHECK THE BEACON CHANNEL
const ivec2 UseA=ivec2(202,17); // E   PRESS RELAY A
const ivec2 UseB=ivec2(207,17); // E   PRESS RELAY B
const ivec2 UseP=ivec2(212,17); // E   START TURBINE
const ivec2 Plus=ivec2(217,13); // E   ADD 3 BAR
const ivec2 Minus=ivec2(221,17); // E   RELEASE 2 BAR
const ivec2 RotA=ivec2(226,20); // E   ROTATE MIRROR M1
const ivec2 RotB=ivec2(231,20); // E   ROTATE MIRROR M2
const ivec2 Coil1=ivec2(236,19); // E   TOGGLE LEFT BUS
const ivec2 Coil2=ivec2(241,21); // E   TOGGLE CENTRE BUS
const ivec2 Coil3=ivec2(247,20); // E   TOGGLE RIGHT BUS
const ivec2 Tune=ivec2(252,18); // E   CHANGE CHANNEL
const ivec2 Send=ivec2(257,12); // E   TRANSMIT
const ivec2 Bar0=ivec2(260,19); // PRESSURE  0 / 4 BAR
const ivec2 Bar1=ivec2(265,19); // PRESSURE  1 / 4 BAR
const ivec2 Bar2=ivec2(270,19); // PRESSURE  2 / 4 BAR
const ivec2 Bar3=ivec2(275,19); // PRESSURE  3 / 4 BAR
const ivec2 Bar4=ivec2(280,19); // PRESSURE  4 / 4 BAR
const ivec2 Bar5=ivec2(285,19); // PRESSURE  5 / 4 BAR
const ivec2 Bar6=ivec2(290,19); // PRESSURE  6 / 4 BAR
const ivec2 Bar7=ivec2(295,19); // PRESSURE  7 / 4 BAR
const ivec2 Bar8=ivec2(300,19); // PRESSURE  8 / 4 BAR
const ivec2 Bar9=ivec2(305,19); // PRESSURE  9 / 4 BAR
const ivec2 Ch0=ivec2(310,20); // TUNER  /  CHANNEL 01
const ivec2 Ch1=ivec2(315,20); // TUNER  /  CHANNEL 02
const ivec2 Ch2=ivec2(320,20); // TUNER  /  CHANNEL 03
const ivec2 Ch3=ivec2(325,20); // TUNER  /  CHANNEL 04
const ivec2 PrismTip=ivec2(330,43); // TURN THE CRYSTAL TO AIM THE EXIT BEAM AT RX
const ivec2 RotCrystal=ivec2(341,18); // E   ROTATE CRYSTAL
const ivec2 Cryo=ivec2(346,9); // CRYO / F6
const ivec2 Phase=ivec2(349,14); // RESONANCE / G7
const ivec2 Dock=ivec2(353,16); // LAUNCH DOCK / H8
const ivec2 CryoGoal=ivec2(357,17); // METER THE COOLANT
const ivec2 CryoTip=ivec2(362,51); // LEAVE 4 L IN TANK A   /   A HOLDS 5 L   B HOLDS 3 L
const ivec2 PhaseGoal=ivec2(375,10); // PHASE LOCK
const ivec2 PhaseTip=ivec2(378,49); // LATCH WHEN THE MOVING PULSE CROSSES THE GOLD MARK
const ivec2 DockGoal=ivec2(391,20); // PLOT THE FLIGHT PATH
const ivec2 DockTip=ivec2(396,48); // WALK THE CHART BY THE WINDOW   /   START ON GOLD
const ivec2 Full=ivec2(408,31); // NO FLOW   CHECK THE TANK LEVELS
const ivec2 Missed=ivec2(416,39); // MISSED THE MARK   /   TRY THE NEXT PASS
const ivec2 BadTile=ivec2(426,36); // OFF COURSE   /   START AGAIN AT GOLD
const ivec2 Fill=ivec2(435,15); // E   FILL TANK A
const ivec2 Pour=ivec2(439,17); // E   POUR A INTO B
const ivec2 Drain=ivec2(444,16); // E   DRAIN TANK B
const ivec2 Latch=ivec2(448,21); // E   LATCH ACTIVE RING
const ivec2 ATank=ivec2(454,6); // TANK A
const ivec2 BTank=ivec2(456,6); // TANK B
const ivec2 Hold1=ivec2(458,10); // RING 1 / 3
const ivec2 Hold2=ivec2(461,10); // RING 2 / 3
const ivec2 Hold3=ivec2(464,10); // RING 3 / 3
const ivec2 Flight=ivec2(467,31); // FLIGHT RECORDER   /   INTAKE 07
const ivec2 Victory=ivec2(475,16); // MISSION COMPLETE
const ivec2 Outcome=ivec2(479,23); // ALL 18 SECTORS RESTORED
const ivec2 Depart=ivec2(485,17); // DEPARTURE CLEARED
const ivec2 EndKeys=ivec2(490,28); // E   EXPLORE      R   RESTART
const ivec2 Settled=ivec2(497,20); // FLIGHT PATH ACCEPTED
const ivec2 Explore=ivec2(502,33); // STATION ONLINE   /   R TO RESTART
const ivec2 L0=ivec2(511,3); // 0 L
const ivec2 L1=ivec2(512,3); // 1 L
const ivec2 L2=ivec2(513,3); // 2 L
const ivec2 L3=ivec2(514,3); // 3 L
const ivec2 L4=ivec2(515,3); // 4 L
const ivec2 L5=ivec2(516,3); // 5 L
const ivec2 Freight=ivec2(517,9); // LOAD CELL
const ivec2 Silo=ivec2(520,9); // SHOT SILO
const ivec2 Arc=ivec2(523,9); // ARC COURT
const ivec2 Wind=ivec2(526,11); // WIND TUNNEL
const ivec2 Weight=ivec2(529,11); // WEIGH HOUSE
const ivec2 Tide=ivec2(532,10); // TIDAL WELL
const ivec2 Bell=ivec2(535,12); // BELL FOUNDRY
const ivec2 Span=ivec2(538,11); // SPRING SPAN
const ivec2 Impact=ivec2(541,11); // IMPACT LINE
const ivec2 Crane=ivec2(544,11); // POLAR CRANE
const ivec2 FreightTip=ivec2(547,37); // PUSH THE STRIPED CRATE ONTO THE SCALE
const ivec2 SiloTip=ivec2(557,40); // COLLECT FIVE SHOTS THEN CLOSE THE OUTLET
const ivec2 ArcTip=ivec2(567,51); // F TO TAKE A BALL / AIM AND THROW IT THROUGH THE RIM
const ivec2 WindTip=ivec2(580,40); // POWER THE BLOWER AND ALIGN THE FLOW VANE
const ivec2 WeightTip=ivec2(590,36); // PLACE BOTH WEIGHTS ON THE SPRING PAN
const ivec2 TideTip=ivec2(599,30); // HOLD THE BUOY AT THE GOLD MARK
const ivec2 BellTip=ivec2(607,36); // PULSE AT CENTRE WHILE SWINGING RIGHT
const ivec2 SpanTip=ivec2(616,49); // JUMP ON THE THREE SPRING DECKS FROM LEFT TO RIGHT
const ivec2 ImpactTip=ivec2(629,56); // STRIKE THE AMBER BALL WITH THE SILVER BALL INTO THE RING
const ivec2 CraneTip=ivec2(643,55); // LIFT THE CORE / MOVE THE GANTRY / RELEASE ABOVE THE PAD
const ivec2 Outlet=ivec2(657,17); // E   TOGGLE OUTLET
const ivec2 Blower=ivec2(662,17); // E   TOGGLE BLOWER
const ivec2 Vane=ivec2(667,13); // E   TURN VANE
const ivec2 Flood=ivec2(671,36); // E   CYCLE FILL / HOLD / DRAIN / HOLD
const ivec2 Swing=ivec2(680,22); // E   PULSE THE PENDULUM
const ivec2 Lift=ivec2(686,17); // E   SWITCH MAGNET
const ivec2 Travel=ivec2(691,15); // E   MOVE GANTRY
const ivec2 Grab=ivec2(695,11); // F   PICK UP
const ivec2 Carry=ivec2(698,24); // LMB   THROW     F   DROP
const ivec2 LocalReset=ivec2(704,27); // BACKSPACE   RESET THIS ROOM
const ivec2 WingNext=ivec2(711,28); // TRANSFER TO THE PHYSICS WING
const ivec2 P0=ivec2(718,1); // 0
const ivec2 P1=ivec2(719,1); // 1
const ivec2 P2=ivec2(720,1); // 2
const ivec2 P3=ivec2(721,1); // 3
const ivec2 P4=ivec2(722,1); // 4
const ivec2 P5=ivec2(723,1); // 5
const ivec2 P6=ivec2(724,1); // 6
const ivec2 P7=ivec2(725,1); // 7
const ivec2 P8=ivec2(726,1); // 8
const ivec2 P9=ivec2(727,1); // 9
const ivec2 P10=ivec2(728,2); // 10
const ivec2 P11=ivec2(729,2); // 11
const ivec2 P12=ivec2(730,2); // 12
const ivec2 Balls=ivec2(731,9); // COLLECTED
const ivec2 Loads=ivec2(734,6); // LOADED
const ivec2 Decks=ivec2(736,8); // CONTACTS
const ivec2 FanOn=ivec2(738,9); // BLOWER ON
const ivec2 FanOff=ivec2(741,10); // BLOWER OFF
const ivec2 Straight=ivec2(744,14); // VANE  /  CATCH
const ivec2 Cross=ivec2(748,14); // VANE  /  PURGE
const ivec2 MagOn=ivec2(752,9); // MAGNET ON
const ivec2 MagOff=ivec2(755,10); // MAGNET OFF
const ivec2 Home=ivec2(758,15); // GANTRY  /  LOAD
const ivec2 Away=ivec2(762,15); // GANTRY  /  DOCK
const ivec2 HoldFlow=ivec2(766,14); // VALVE  /  HOLD
const ivec2 FillFlow=ivec2(770,14); // VALVE  /  FILL
const ivec2 DrainFlow=ivec2(774,15); // VALVE  /  DRAIN
const ivec2 GrabHelp=ivec2(778,27); // F  GRAB / DROP   LMB  THROW
const ivec2 CargoGoal=ivec2(785,18); // PARK THE CONTAINER
const ivec2 SiloGoal=ivec2(790,14); // METER THE SHOT
const ivec2 ArcGoal=ivec2(794,14); // SCORE A BASKET
const ivec2 WindGoal=ivec2(798,17); // STEER THE AIRFLOW
const ivec2 WeightGoal=ivec2(803,14); // LOAD THE SCALE
const ivec2 TideGoal=ivec2(807,21); // BALANCE THE WATERLINE
const ivec2 BellGoal=ivec2(813,17); // STRIKE THE CHIMES
const ivec2 SpanGoal=ivec2(818,22); // CROSS THE SPRING DECKS
const ivec2 ImpactGoal=ivec2(824,17); // TRANSFER MOMENTUM
const ivec2 CraneGoal=ivec2(829,13); // DOCK THE CORE
const uint copyWords[]=uint[](
    0x41544e49u, 0x2f20454bu, 0x20373020u,
    0x53455250u, 0x45525553u, 0x42202f20u, 0x20202032u,
    0x4954504fu, 0x2f205343u, 0x20334320u,
    0x55444e49u, 0x4f495443u, 0x202f204eu, 0x20203444u,
    0x494c5055u, 0x2f204b4eu, 0x20354520u,
    0x4556494cu, 0x20545220u,
    0x48544150u, 0x41525420u, 0x20204543u,
    0x20203146u, 0x544e4f43u, 0x534c4f52u,
    0x45444e55u, 0x574f5452u,
    0x44534157u, 0x4f4d2020u, 0x20204556u, 0x48532020u, 0x20544649u, 0x4e555220u,
    0x43494c43u, 0x4c20204bu, 0x204b4f4fu, 0x53452020u, 0x52202043u, 0x41454c45u, 0x20204553u,
    0x43415053u, 0x4a202045u, 0x20504d55u, 0x20452020u, 0x45535520u,
    0x43494c43u, 0x4157204bu, 0x20524554u, 0x4e455320u, 0x49522044u, 0x454c5050u,
    0x20203246u, 0x2f205452u, 0x20545020u, 0x33462020u, 0x55482020u, 0x20202044u,
    0x52202052u, 0x41545345u, 0x20205452u, 0x53452020u, 0x45202043u, 0x20544958u,
    0x4c454946u, 0x414d2044u, 0x4c41554eu,
    0x52415453u, 0x48542054u, 0x55542045u, 0x4e494252u, 0x20202045u,
    0x52415453u, 0x524f2054u, 0x20524544u, 0x20422020u, 0x2041202fu, 0x5550202fu, 0x2020504du,
    0x4e4f2042u, 0x454e494cu, 0x4e202020u, 0x20545845u, 0x4e4f2041u, 0x53455720u, 0x41472054u, 0x52454c4cu, 0x20202059u,
    0x4e412041u, 0x20422044u, 0x494c4e4fu, 0x2020454eu, 0x41545320u, 0x45205452u, 0x20545341u, 0x504d5550u,
    0x414c4142u, 0x2045434eu, 0x53455250u, 0x45525553u,
    0x47524154u, 0x34205445u, 0x52414220u, 0x2f202020u, 0x56202020u, 0x45564c41u, 0x332b2053u, 0x444e4120u, 0x20322d20u,
    0x54554f52u, 0x48542045u, 0x45422045u, 0x20204d41u,
    0x204d4941u, 0x4120314du, 0x4d20444eu, 0x54412032u, 0x45485420u, 0x59524320u, 0x4c415453u,
    0x52454e45u, 0x45534947u, 0x4c4c4120u, 0x52485420u, 0x43204545u, 0x534c494fu,
    0x48434145u, 0x49575320u, 0x20484354u, 0x4f534c41u, 0x494c4620u, 0x41205350u, 0x43414a44u, 0x20544e45u, 0x4c494f43u, 0x20202053u,
    0x544e4f43u, 0x20544341u, 0x20454854u, 0x43414542u, 0x20204e4fu,
    0x4354414du, 0x48542048u, 0x45422045u, 0x4e4f4341u, 0x41484320u, 0x4c454e4eu, 0x45485420u, 0x5254204eu, 0x4d534e41u, 0x20205449u,
    0x4b4c5542u, 0x44414548u, 0x4c4e5520u, 0x454b434fu, 0x20202044u,
    0x45455247u, 0x4e49204eu, 0x4c524554u, 0x204b434fu, 0x20202f20u, 0x52505041u, 0x4843414fu, 0x204f5420u, 0x4e45504fu,
    0x494c5055u, 0x45204b4eu, 0x42415453u, 0x4853494cu, 0x20204445u,
    0x54415453u, 0x204e4f49u, 0x5754454eu, 0x204b524fu, 0x54534552u, 0x4445524fu,
    0x55514553u, 0x45434e45u, 0x53455220u, 0x20205445u, 0x2f204220u, 0x2f204120u, 0x4d555020u, 0x20202050u,
    0x494d494cu, 0x45522054u, 0x45484341u, 0x20202044u, 0x20595254u, 0x20454854u, 0x4548544fu, 0x41562052u, 0x2045564cu,
    0x43204f4eu, 0x49525241u, 0x20205245u, 0x45484320u, 0x54204b43u, 0x42204548u, 0x4f434145u, 0x4843204eu, 0x454e4e41u, 0x2020204cu,
    0x20202045u, 0x53455250u, 0x45522053u, 0x2059414cu, 0x20202041u,
    0x20202045u, 0x53455250u, 0x45522053u, 0x2059414cu, 0x20202042u,
    0x20202045u, 0x52415453u, 0x55542054u, 0x4e494252u, 0x20202045u,
    0x20202045u, 0x20444441u, 0x41422033u, 0x20202052u,
    0x20202045u, 0x454c4552u, 0x20455341u, 0x41422032u, 0x20202052u,
    0x20202045u, 0x41544f52u, 0x4d204554u, 0x4f525249u, 0x314d2052u,
    0x20202045u, 0x41544f52u, 0x4d204554u, 0x4f525249u, 0x324d2052u,
    0x20202045u, 0x47474f54u, 0x4c20454cu, 0x20544645u, 0x20535542u,
    0x20202045u, 0x47474f54u, 0x4320454cu, 0x52544e45u, 0x55422045u, 0x20202053u,
    0x20202045u, 0x47474f54u, 0x5220454cu, 0x54484749u, 0x53554220u,
    0x20202045u, 0x4e414843u, 0x43204547u, 0x4e4e4148u, 0x20204c45u,
    0x20202045u, 0x4e415254u, 0x54494d53u,
    0x53455250u, 0x45525553u, 0x20302020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20312020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20322020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20332020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20342020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20352020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20362020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20372020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20382020u, 0x2034202fu, 0x20524142u,
    0x53455250u, 0x45525553u, 0x20392020u, 0x2034202fu, 0x20524142u,
    0x454e5554u, 0x2f202052u, 0x48432020u, 0x454e4e41u, 0x3130204cu,
    0x454e5554u, 0x2f202052u, 0x48432020u, 0x454e4e41u, 0x3230204cu,
    0x454e5554u, 0x2f202052u, 0x48432020u, 0x454e4e41u, 0x3330204cu,
    0x454e5554u, 0x2f202052u, 0x48432020u, 0x454e4e41u, 0x3430204cu,
    0x4e525554u, 0x45485420u, 0x59524320u, 0x4c415453u, 0x204f5420u, 0x204d4941u, 0x20454854u, 0x54495845u, 0x41454220u, 0x5441204du, 0x20585220u,
    0x20202045u, 0x41544f52u, 0x43204554u, 0x54535952u, 0x20204c41u,
    0x4f595243u, 0x46202f20u, 0x20202036u,
    0x4f534552u, 0x434e414eu, 0x202f2045u, 0x20203747u,
    0x4e55414cu, 0x44204843u, 0x204b434fu, 0x3848202fu,
    0x4554454du, 0x48542052u, 0x4f432045u, 0x4e414c4fu, 0x20202054u,
    0x5641454cu, 0x20342045u, 0x4e49204cu, 0x4e415420u, 0x2041204bu, 0x202f2020u, 0x20412020u, 0x444c4f48u, 0x20352053u, 0x2020204cu, 0x4f482042u, 0x2053444cu, 0x204c2033u,
    0x53414850u, 0x4f4c2045u, 0x20204b43u,
    0x4354414cu, 0x48572048u, 0x54204e45u, 0x4d204548u, 0x4e49564fu, 0x55502047u, 0x2045534cu, 0x534f5243u, 0x20534553u, 0x20454854u, 0x444c4f47u, 0x52414d20u, 0x2020204bu,
    0x544f4c50u, 0x45485420u, 0x494c4620u, 0x20544847u, 0x48544150u,
    0x4b4c4157u, 0x45485420u, 0x41484320u, 0x42205452u, 0x48542059u, 0x49572045u, 0x574f444eu, 0x2f202020u, 0x53202020u, 0x54524154u, 0x204e4f20u, 0x444c4f47u,
    0x46204f4eu, 0x20574f4cu, 0x48432020u, 0x204b4345u, 0x20454854u, 0x4b4e4154u, 0x56454c20u, 0x20534c45u,
    0x5353494du, 0x54204445u, 0x4d204548u, 0x204b5241u, 0x202f2020u, 0x52542020u, 0x48542059u, 0x454e2045u, 0x50205458u, 0x20535341u,
    0x2046464fu, 0x52554f43u, 0x20204553u, 0x20202f20u, 0x41545320u, 0x41205452u, 0x4e494147u, 0x20544120u, 0x444c4f47u,
    0x20202045u, 0x4c4c4946u, 0x4e415420u, 0x2041204bu,
    0x20202045u, 0x52554f50u, 0x49204120u, 0x204f544eu, 0x20202042u,
    0x20202045u, 0x49415244u, 0x4154204eu, 0x42204b4eu,
    0x20202045u, 0x4354414cu, 0x43412048u, 0x45564954u, 0x4e495220u, 0x20202047u,
    0x4b4e4154u, 0x20204120u,
    0x4b4e4154u, 0x20204220u,
    0x474e4952u, 0x2f203120u, 0x20203320u,
    0x474e4952u, 0x2f203220u, 0x20203320u,
    0x474e4952u, 0x2f203320u, 0x20203320u,
    0x47494c46u, 0x52205448u, 0x524f4345u, 0x20524544u, 0x202f2020u, 0x4e492020u, 0x454b4154u, 0x20373020u,
    0x5353494du, 0x204e4f49u, 0x504d4f43u, 0x4554454cu,
    0x204c4c41u, 0x53203831u, 0x4f544345u, 0x52205352u, 0x4f545345u, 0x20444552u,
    0x41504544u, 0x52555452u, 0x4c432045u, 0x45524145u, 0x20202044u,
    0x20202045u, 0x4c505845u, 0x2045524fu, 0x20202020u, 0x20205220u, 0x53455220u, 0x54524154u,
    0x47494c46u, 0x50205448u, 0x20485441u, 0x45434341u, 0x44455450u,
    0x54415453u, 0x204e4f49u, 0x494c4e4fu, 0x2020454eu, 0x20202f20u, 0x54205220u, 0x4552204fu, 0x52415453u, 0x20202054u,
    0x204c2030u,
    0x204c2031u,
    0x204c2032u,
    0x204c2033u,
    0x204c2034u,
    0x204c2035u,
    0x44414f4cu, 0x4c454320u, 0x2020204cu,
    0x544f4853u, 0x4c495320u, 0x2020204fu,
    0x20435241u, 0x52554f43u, 0x20202054u,
    0x444e4957u, 0x4e555420u, 0x204c454eu,
    0x47494557u, 0x4f482048u, 0x20455355u,
    0x41444954u, 0x4557204cu, 0x20204c4cu,
    0x4c4c4542u, 0x554f4620u, 0x5952444eu,
    0x49525053u, 0x5320474eu, 0x204e4150u,
    0x41504d49u, 0x4c205443u, 0x20454e49u,
    0x414c4f50u, 0x52432052u, 0x20454e41u,
    0x48535550u, 0x45485420u, 0x52545320u, 0x44455049u, 0x41524320u, 0x4f204554u, 0x204f544eu, 0x20454854u, 0x4c414353u, 0x20202045u,
    0x4c4c4f43u, 0x20544345u, 0x45564946u, 0x4f485320u, 0x54205354u, 0x204e4548u, 0x534f4c43u, 0x48542045u, 0x554f2045u, 0x54454c54u,
    0x4f542046u, 0x4b415420u, 0x20412045u, 0x4c4c4142u, 0x41202f20u, 0x41204d49u, 0x5420444eu, 0x574f5248u, 0x20544920u, 0x4f524854u, 0x20484755u, 0x20454854u, 0x204d4952u,
    0x45574f50u, 0x48542052u, 0x4c422045u, 0x5245574fu, 0x444e4120u, 0x494c4120u, 0x54204e47u, 0x46204548u, 0x20574f4cu, 0x454e4156u,
    0x43414c50u, 0x4f422045u, 0x57204854u, 0x48474945u, 0x4f205354u, 0x4854204eu, 0x50532045u, 0x474e4952u, 0x4e415020u,
    0x444c4f48u, 0x45485420u, 0x4f554220u, 0x54412059u, 0x45485420u, 0x4c4f4720u, 0x414d2044u, 0x20204b52u,
    0x534c5550u, 0x54412045u, 0x4e454320u, 0x20455254u, 0x4c494857u, 0x57532045u, 0x49474e49u, 0x5220474eu, 0x54484749u,
    0x504d554au, 0x204e4f20u, 0x20454854u, 0x45524854u, 0x50532045u, 0x474e4952u, 0x43454420u, 0x4620534bu, 0x204d4f52u, 0x5446454cu, 0x204f5420u, 0x48474952u, 0x20202054u,
    0x49525453u, 0x5420454bu, 0x41204548u, 0x5245424du, 0x4c414220u, 0x4957204cu, 0x54204854u, 0x53204548u, 0x45564c49u, 0x41422052u, 0x49204c4cu, 0x204f544eu, 0x20454854u, 0x474e4952u,
    0x5446494cu, 0x45485420u, 0x524f4320u, 0x202f2045u, 0x45564f4du, 0x45485420u, 0x4e414720u, 0x20595254u, 0x4552202fu, 0x5341454cu, 0x42412045u, 0x2045564fu, 0x20454854u, 0x20444150u,
    0x20202045u, 0x47474f54u, 0x4f20454cu, 0x454c5455u, 0x20202054u,
    0x20202045u, 0x47474f54u, 0x4220454cu, 0x45574f4cu, 0x20202052u,
    0x20202045u, 0x4e525554u, 0x4e415620u, 0x20202045u,
    0x20202045u, 0x4c435943u, 0x49462045u, 0x2f204c4cu, 0x4c4f4820u, 0x202f2044u, 0x49415244u, 0x202f204eu, 0x444c4f48u,
    0x20202045u, 0x534c5550u, 0x48542045u, 0x45502045u, 0x4c55444eu, 0x20204d55u,
    0x20202045u, 0x54495753u, 0x4d204843u, 0x454e4741u, 0x20202054u,
    0x20202045u, 0x45564f4du, 0x4e414720u, 0x20595254u,
    0x20202046u, 0x4b434950u, 0x20505520u,
    0x20424d4cu, 0x48542020u, 0x20574f52u, 0x20202020u, 0x20202046u, 0x504f5244u,
    0x4b434142u, 0x43415053u, 0x20202045u, 0x45534552u, 0x48542054u, 0x52205349u, 0x204d4f4fu,
    0x4e415254u, 0x52454653u, 0x204f5420u, 0x20454854u, 0x53594850u, 0x20534349u, 0x474e4957u,
    0x20202030u,
    0x20202031u,
    0x20202032u,
    0x20202033u,
    0x20202034u,
    0x20202035u,
    0x20202036u,
    0x20202037u,
    0x20202038u,
    0x20202039u,
    0x20203031u,
    0x20203131u,
    0x20203231u,
    0x4c4c4f43u, 0x45544345u, 0x20202044u,
    0x44414f4cu, 0x20204445u,
    0x544e4f43u, 0x53544341u,
    0x574f4c42u, 0x4f205245u, 0x2020204eu,
    0x574f4c42u, 0x4f205245u, 0x20204646u,
    0x454e4156u, 0x202f2020u, 0x54414320u, 0x20204843u,
    0x454e4156u, 0x202f2020u, 0x52555020u, 0x20204547u,
    0x4e47414du, 0x4f205445u, 0x2020204eu,
    0x4e47414du, 0x4f205445u, 0x20204646u,
    0x544e4147u, 0x20205952u, 0x4c20202fu, 0x2044414fu,
    0x544e4147u, 0x20205952u, 0x4420202fu, 0x204b434fu,
    0x564c4156u, 0x2f202045u, 0x4f482020u, 0x2020444cu,
    0x564c4156u, 0x2f202045u, 0x49462020u, 0x20204c4cu,
    0x564c4156u, 0x2f202045u, 0x52442020u, 0x204e4941u,
    0x47202046u, 0x20424152u, 0x5244202fu, 0x2020504fu, 0x424d4c20u, 0x48542020u, 0x20574f52u,
    0x4b524150u, 0x45485420u, 0x4e4f4320u, 0x4e494154u, 0x20205245u,
    0x4554454du, 0x48542052u, 0x48532045u, 0x2020544fu,
    0x524f4353u, 0x20412045u, 0x4b534142u, 0x20205445u,
    0x45455453u, 0x48542052u, 0x49412045u, 0x4f4c4652u, 0x20202057u,
    0x44414f4cu, 0x45485420u, 0x41435320u, 0x2020454cu,
    0x414c4142u, 0x2045434eu, 0x20454854u, 0x45544157u, 0x4e494c52u, 0x20202045u,
    0x49525453u, 0x5420454bu, 0x43204548u, 0x454d4948u, 0x20202053u,
    0x534f5243u, 0x48542053u, 0x50532045u, 0x474e4952u, 0x43454420u, 0x2020534bu,
    0x4e415254u, 0x52454653u, 0x4d4f4d20u, 0x55544e45u, 0x2020204du,
    0x4b434f44u, 0x45485420u, 0x524f4320u, 0x20202045u
);
float lettering(vec2 p,ivec2 label,float scale) {
    ivec2 g=ivec2(floor(p/scale));
    if(any(lessThan(g,ivec2(0))) || g.y>=7 || g.x>=label.y*6 || g.x%6>=5) return 0.;
    int ch=g.x/6;
    uint code=(copyWords[label.x+ch/4]>>uint((ch%4)*8))&255u;
    uvec2 bits=glyphs[code-32u];
    return float(((bits[g.y/4]>>uint(5*(g.y%4)))>>uint(4-g.x%6))&1u);
}
bool rect(vec2 p,vec2 origin,vec2 size) { vec2 q=p-origin;return all(greaterThanEqual(q,vec2(0)))&&all(lessThan(q,size)); }
void label(inout vec3 c,vec2 p,vec2 origin,ivec2 str,float scale,vec3 ink){
    c=mix(c,vec3(.025,.037,.035),lettering(p-origin-vec2(0,1),str,scale)*.85);
    c=mix(c,ink,lettering(p-origin,str,scale));
}
vec3 overlay(vec3 c,vec2 pixel,vec2 size) {

    float scale=max(1.,floor(size.y/650.));
    vec2 p=pixel/scale,res=size/scale;
    const vec3 paper=vec3(.88,.91,.84), gold=vec3(1.,.64,.27), aqua=vec3(.38,.91,.82);
    if((frame.state.x&8u)!=0u) {
        float t=frame.effects.w;
        float bar=smoothstep(0.,1.1,t)*res.y*.085;
        if(p.y<bar || p.y>res.y-bar)c*=.14;
        if(t>.65) {
            float w=min(res.x-16.,420.),h=104.;
            vec2 o=vec2((res.x-w)*.5,res.y*.74-h*.5);
            if(rect(p,o,vec2(w,h)))c=mix(c,vec3(.013,.031,.041),smoothstep(.65,1.5,t)*.89);
            float titleSize=res.x<340.?2.:3.;
            label(c,p,vec2(res.x*.5-float(Flight.y)*3.,o.y+11.),Flight,1.,aqua);
            label(c,p,vec2(res.x*.5-float(Victory.y)*3.*titleSize,o.y+31.),Victory,titleSize,paper);
            label(c,p,vec2(res.x*.5-float(Outcome.y)*3.,o.y+62.),Outcome,1.,gold);
            ivec2 foot=t>=3.?EndKeys:Depart;
            label(c,p,vec2(res.x*.5-float(foot.y)*3.,o.y+86.),foot,1.,paper);
        }
        return c;
    }
    if((frame.state.x&4u)!=0u)return c;
    vec2 corner=vec2(22,19);
    label(c,p,corner,Title,2.,paper);
    int room=int(frame.effects.z);
    const ivec2 names[18]=ivec2[](Sector,Annex,Optics,Induction,Comms,Cryo,Phase,Dock,Freight,Silo,Arc,Wind,Weight,Tide,Bell,Span,Impact,Crane);
    label(c,p,corner+vec2(0,21),names[room],1.,aqua);
    ivec2 mode=(frame.state.x&1u)!=0u?PT:RT;
    label(c,p,vec2(res.x-23.-float(mode.y*6),22),mode,1.,aqua);
    uint s=frame.state.y;
    const uint bits[8]=uint[](2u,7u,10u,14u,17u,27u,30u,31u);
    bool solved=room<8?(s&(1u<<bits[clamp(room,0,7)]))!=0u:((frame.state.w>>(3+room-8))&1u)!=0u;
    const ivec2 tasks[18]=ivec2[](IntakeGoal,PressureGoal,OpticsGoal,GridGoal,RadioGoal,CryoGoal,PhaseGoal,DockGoal,CargoGoal,SiloGoal,ArcGoal,WindGoal,WeightGoal,TideGoal,BellGoal,SpanGoal,ImpactGoal,CraneGoal);
    const ivec2 tips[18]=ivec2[](IntakeRoute,PressureTip,OpticsTip,GridTip,RadioTip,CryoTip,PhaseTip,DockTip,FreightTip,SiloTip,ArcTip,WindTip,WeightTip,TideTip,BellTip,SpanTip,ImpactTip,CraneTip);
    ivec2 goal=tasks[room],tip=tips[room];
    if(room==0 && (s&3u)!=0u)tip=(s&3u)==3u?GoPump:GoA;
    const ivec2 bars[10]=ivec2[](Bar0,Bar1,Bar2,Bar3,Bar4,Bar5,Bar6,Bar7,Bar8,Bar9);
    const ivec2 channels[4]=ivec2[](Ch0,Ch1,Ch2,Ch3);
    if(room==2 && (s&(3u<<8))==(3u<<8))tip=PrismTip;
    if(room==1)goal=bars[(s>>3)&15u];
    if(room==4)goal=channels[(s>>15)&3u];
    const ivec2 rings[3]=ivec2[](Hold1,Hold2,Hold3);
    if(room==6 && !solved)goal=rings[(s>>28)&3u];
    if(solved){goal=room==17?Victory:room==7?Settled:room==4?Done:Access;tip=room==17?Explore:room==7?WingNext:Approach;}
    if(frame.effects.w>0.)tip=room==0?Retry:room==1?Range:room==5?Full:room==6?Missed:room==7?BadTile:Mismatch;
    vec2 lower=vec2(22,res.y-47.);
    if(rect(p,lower-vec2(8,6),vec2(3,34)))c=solved?aqua:gold;
    label(c,p,lower,goal,res.x<660.?1.:2.,paper);
    label(c,p,lower+vec2(0,19),tip,1.,frame.effects.w>0.?vec3(1.,.34,.19):solved?aqua:gold);
    if(room>=8){
        label(c,p,res-vec2(190,41),LocalReset,1.,aqua);
        uint flags=(frame.state.w>>18)&3u;
        if(room==13){
            label(c,p,lower-vec2(0,18),flags==1u?FillFlow:flags==3u?DrainFlow:HoldFlow,1.,aqua);
        }else if(room==11 || room==17){
            ivec2 left=room==11?((flags&1u)!=0u?FanOn:FanOff):((flags&1u)!=0u?MagOn:MagOff);
            ivec2 right=room==11?((flags&2u)!=0u?Straight:Cross):((flags&2u)!=0u?Away:Home);
            label(c,p,lower-vec2(0,18),left,1.,aqua);label(c,p,lower+vec2(95,-18),right,1.,paper);
        }else if(room==9 || room==12 || room==15){
            const ivec2 digits[13]=ivec2[](P0,P1,P2,P3,P4,P5,P6,P7,P8,P9,P10,P11,P12);
            label(c,p,lower-vec2(0,18),room==9?Balls:room==12?Loads:Decks,1.,aqua);
            label(c,p,lower+vec2(65,-18),digits[min(12u,(frame.state.w>>13)&31u)],1.,paper);
        }
    }
    if(room==5){
        const ivec2 levels[6]=ivec2[](L0,L1,L2,L3,L4,L5);
        label(c,p,lower-vec2(0,20),ATank,1.,aqua);label(c,p,lower+vec2(50,-20),levels[(s>>22)&7u],1.,paper);
        label(c,p,lower+vec2(100,-20),BTank,1.,aqua);label(c,p,lower+vec2(150,-20),levels[(s>>25)&3u],1.,paper);
    }
    label(c,p,res-vec2(91,22),Hint,1.,paper);
    vec2 center=floor(res*.5),delta=abs(p-center);
    if(max(delta.x,delta.y)<1.)c=mix(c,paper,.85);
    const ivec2 actions[24]=ivec2[](UseA,UseB,UseP,Plus,Minus,RotA,RotB,Coil1,Coil2,Coil3,Tune,Send,RotCrystal,Fill,Pour,Drain,Latch,Outlet,Blower,Vane,Flood,Swing,Lift,Travel);
    if(frame.state.z>0u && (!solved || room==2 || room>=8)) {
        ivec2 action=actions[frame.state.z-1u];
        vec2 origin=center+vec2(-float(action.y)*3.,23.);
        if(rect(p,origin-vec2(7,5),vec2(action.y*6+14,17)))c*=.25;
        label(c,p,origin,action,1.,gold);
    }
    if((frame.state.w&(3u<<20))!=0u){
        ivec2 action=(frame.state.w&(1u<<20))!=0u?Carry:Grab;
        label(c,p,center+vec2(-float(action.y)*3.,43.),action,1.,aqua);
    }
    if((frame.state.x&2u)!=0u) {
        vec2 o=vec2(22,75);
        if(rect(p,o-vec2(8,8),vec2(189,150)))c=mix(c,vec3(.04,.065,.065),.93);
        label(c,p,o,Input,1.,aqua);
        label(c,p,o+vec2(0,20),Mouse,1.,paper);
        label(c,p,o+vec2(0,37),Move,1.,paper);
        label(c,p,o+vec2(0,54),Jump,1.,paper);
        label(c,p,o+vec2(0,71),Water,1.,paper);
        label(c,p,o+vec2(0,88),Modes,1.,paper);
        label(c,p,o+vec2(0,105),Restart,1.,paper);
        label(c,p,o+vec2(0,122),GrabHelp,1.,paper);
    }
    return c;
}
