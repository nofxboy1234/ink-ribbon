/* Auto-generated room metadata for exact 4K blueprint map (assets/maps.irmap) */
#ifndef IR_WORLD_MAP_DATA_H
#define IR_WORLD_MAP_DATA_H

#include "world.h"

typedef struct RoomSpec {
  int id;
  const char *name;
  const char *label;
  float label_x, label_y;
  FloorId floor;
  bool initially_revealed;
  bool outline_only;
  float bx0, by0, bx1, by1;
} RoomSpec;

static const RoomSpec g_room_specs[77] = {
  {0, "West Courtyard", "", 80.73f, 374.55f, FLOOR_1F, true, false, -0.36f, 325.09f, 217.09f, 431.27f},
  {1, "Entrance", "Entrance", 323.64f, 409.09f, FLOOR_1F, false, false, 217.09f, 353.82f, 428.73f, 454.91f},
  {2, "East Courtyard", "", 557.09f, 389.09f, FLOOR_1F, false, false, 422.18f, 318.91f, 648.36f, 431.27f},
  {3, "Main Hall", "Main Hall", 323.64f, 227.27f, FLOOR_1F, false, false, 260.00f, 96.36f, 378.91f, 352.73f},
  {4, "Reception", "Reception", 226.18f, 296.36f, FLOOR_1F, false, false, 187.64f, 272.00f, 260.00f, 324.36f},
  {5, "South West Hallway", "", 120.73f, 305.45f, FLOOR_1F, false, false, 35.27f, 194.55f, 186.55f, 324.36f},
  {6, "North West Hallway", "", 48.00f, 105.45f, FLOOR_1F, false, false, 32.00f, 60.36f, 122.55f, 213.45f},
  {7, "Operations Room", "Operations Room", 86.18f, 114.55f, FLOOR_1F, false, false, 50.55f, 78.18f, 122.91f, 156.00f},
  {8, "Supply Room", "", 86.18f, 181.82f, FLOOR_1F, false, false, 50.55f, 156.36f, 114.91f, 206.55f},
  {9, "Records Room", "Records Room", 89.82f, 258.18f, FLOOR_1F, false, false, 60.36f, 206.91f, 118.18f, 300.73f},
  {10, "West Central Passage", "", 133.45f, 152.73f, FLOOR_1F, false, false, 115.64f, 60.36f, 184.00f, 266.55f},
  {11, "Safety Deposit Room", "Safety Deposit\nRoom", 162.55f, 118.18f, FLOOR_1F, false, false, 143.27f, 63.64f, 182.18f, 173.09f},
  {12, "West Stairway 1F", "", 198.91f, 87.27f, FLOOR_1F, false, false, 183.64f, 60.36f, 244.00f, 210.18f},
  {13, "Darkroom", "Darkroom", 242.55f, 140.00f, FLOOR_1F, false, false, 203.27f, 99.27f, 244.36f, 179.64f},
  {14, "West Office", "West Office", 189.82f, 236.36f, FLOOR_1F, false, false, 138.55f, 211.27f, 259.64f, 300.73f},
  {15, "East Hallway", "", 411.64f, 223.64f, FLOOR_1F, false, false, 378.55f, 153.09f, 593.45f, 337.45f},
  {16, "East Office", "East Office", 475.27f, 267.27f, FLOOR_1F, false, false, 412.00f, 236.73f, 539.27f, 318.18f},
  {17, "Press Room", "Press Room", 482.55f, 161.82f, FLOOR_1F, false, false, 452.73f, 111.27f, 516.36f, 210.91f},
  {18, "Observation Room", "Observation\nRoom", 406.18f, 154.55f, FLOOR_1F, false, false, 378.55f, 130.91f, 427.64f, 172.36f},
  {19, "Interrogation Room", "Interrogation\nRoom", 406.18f, 110.91f, FLOOR_1F, false, false, 369.82f, 90.18f, 427.64f, 130.18f},
  {20, "Small Filing Room", "", 440.73f, 192.73f, FLOOR_1F, false, false, 427.64f, 173.45f, 451.64f, 210.18f},
  {21, "East Stairway 1F", "", 551.64f, 114.55f, FLOOR_1F, false, false, 428.00f, 85.82f, 567.27f, 172.36f},
  {22, "Bathroom", "Bathroom", 560.73f, 187.27f, FLOOR_1F, false, false, 541.45f, 176.36f, 588.73f, 210.18f},
  {23, "Watchman's Room", "Watchman's\nRoom", 580.73f, 263.64f, FLOOR_1F, false, false, 564.73f, 229.82f, 598.18f, 287.64f},
  {24, "Fire Escape", "Fire Escape", 622.55f, 283.64f, FLOOR_1F, false, false, 593.82f, 252.00f, 648.36f, 318.55f},
  {25, "Break Room Hallway", "", 637.09f, 181.82f, FLOOR_1F, false, false, 589.82f, 85.82f, 648.73f, 251.27f},
  {26, "Break Room", "Break Room", 609.82f, 156.36f, FLOOR_1F, false, false, 589.45f, 133.82f, 629.82f, 217.09f},
  {27, "Back Yard", "", 511.64f, 43.64f, FLOOR_1F, false, false, 482.91f, 1.45f, 648.36f, 84.73f},
  {28, "Boiler Room", "Boiler Room", 451.64f, 43.64f, FLOOR_1F, false, true, 421.45f, 0.73f, 482.18f, 65.09f},
  {29, "Underpass", "", 323.64f, 392.00f, FLOOR_B1, false, false, 232.73f, 381.09f, 410.91f, 398.91f},
  {30, "Guardroom", "Guardroom", 323.64f, 412.73f, FLOOR_B1, false, false, 304.73f, 399.64f, 339.27f, 422.91f},
  {31, "Parking Garage", "Parking Garage", 244.36f, 258.18f, FLOOR_B1, false, false, 141.82f, 136.36f, 368.36f, 358.18f},
  {32, "Elevator Controls Room", "Elevator Controls\nRoom", 300.73f, 118.18f, FLOOR_B1, false, false, 252.73f, 65.45f, 338.18f, 174.91f},
  {33, "East Central Passage B1", "", 437.09f, 207.27f, FLOOR_B1, false, false, 368.73f, 169.09f, 558.18f, 348.73f},
  {34, "Firing Range", "Firing Range", 395.27f, 158.18f, FLOOR_B1, false, false, 360.36f, 119.27f, 476.00f, 200.00f},
  {35, "Firing Range Office", "", 449.82f, 107.27f, FLOOR_B1, false, false, 419.64f, 91.27f, 469.82f, 118.18f},
  {36, "Kennel", "Kennel", 468.00f, 276.36f, FLOOR_B1, false, false, 413.45f, 234.55f, 525.82f, 329.45f},
  {37, "Morgue", "Morgue", 593.45f, 320.00f, FLOOR_B1, false, false, 558.55f, 281.45f, 627.64f, 348.00f},
  {38, "Basement Stairway", "", 528.00f, 90.91f, FLOOR_B1, false, false, 480.36f, 83.64f, 626.55f, 168.73f},
  {39, "Generator Room", "Generator Room", 597.09f, 183.64f, FLOOR_B1, false, true, 498.91f, 136.00f, 638.55f, 267.27f},
  {40, "Main Hall 2F", "Main Hall", 323.64f, 234.55f, FLOOR_2F, false, false, 240.73f, 96.36f, 404.36f, 343.27f},
  {41, "Waiting Room", "Waiting Room", 431.64f, 285.45f, FLOOR_2F, false, false, 397.82f, 257.82f, 461.45f, 306.91f},
  {42, "East Hallway 2F", "", 520.73f, 318.18f, FLOOR_2F, false, false, 462.55f, 186.91f, 648.36f, 318.18f},
  {43, "Art Room", "Art Room", 506.18f, 256.36f, FLOOR_2F, false, false, 482.18f, 211.64f, 535.27f, 298.55f},
  {44, "Fire Escape 2F", "Fire Escape", 609.82f, 265.45f, FLOOR_2F, false, false, 572.00f, 273.45f, 638.91f, 318.18f},
  {45, "Roof", "Roof", 609.82f, 125.45f, FLOOR_2F, false, false, 536.00f, 69.82f, 648.36f, 236.73f},
  {46, "East Stairway 2F", "", 526.18f, 138.18f, FLOOR_2F, false, false, 509.45f, 85.82f, 567.64f, 190.91f},
  {47, "Chief's Office", "Chief's Office", 464.36f, 129.09f, FLOOR_2F, false, false, 419.27f, 96.36f, 509.09f, 158.91f},
  {48, "Elevator Passage 2F", "", 338.91f, 72.73f, FLOOR_2F, false, false, 250.18f, 59.27f, 418.91f, 140.36f},
  {49, "Private Collection Room", "Private Collection\nRoom", 435.27f, 230.91f, FLOOR_2F, false, false, 406.55f, 176.00f, 461.45f, 256.73f},
  {50, "Stuffed Tiger Corridor", "", 457.45f, 177.09f, FLOOR_2F, false, false, 406.55f, 159.27f, 508.73f, 195.27f},
  {51, "Library 2F", "Library", 189.82f, 207.27f, FLOOR_2F, false, false, 134.55f, 126.18f, 244.00f, 270.91f},
  {52, "Lounge", "Lounge", 168.00f, 298.18f, FLOOR_2F, false, false, 134.18f, 272.00f, 201.09f, 324.36f},
  {53, "Linen Room", "Linen Room", 82.55f, 281.82f, FLOOR_2F, false, false, 57.09f, 263.64f, 105.45f, 300.73f},
  {54, "S.T.A.R.S. Office", "S.T.A.R.S. Office", 89.82f, 212.73f, FLOOR_2F, false, false, 56.73f, 120.00f, 133.09f, 269.45f},
  {55, "West Hallway 2F", "", 46.18f, 196.36f, FLOOR_2F, false, false, 32.00f, 99.64f, 184.00f, 324.00f},
  {56, "Shower Room", "Shower Room", 111.64f, 80.00f, FLOOR_2F, false, false, 32.00f, 60.36f, 182.18f, 110.91f},
  {57, "West Stairway 2F", "", 213.45f, 110.91f, FLOOR_2F, false, false, 183.27f, 60.36f, 244.00f, 125.09f},
  {58, "Main Hall 3F", "Main Hall", 323.64f, 234.55f, FLOOR_3F, false, false, 245.09f, 96.36f, 397.09f, 343.27f},
  {59, "West Stairway 3F", "", 164.36f, 80.00f, FLOOR_3F, false, false, 132.73f, 60.36f, 244.00f, 117.45f},
  {60, "North West Hallway 3F", "", 80.73f, 70.91f, FLOOR_3F, false, false, 32.00f, 60.36f, 132.36f, 198.55f},
  {61, "South West Hallway 3F", "", 40.73f, 269.09f, FLOOR_3F, false, false, 32.00f, 199.64f, 109.82f, 324.36f},
  {62, "West Storage Room", "West Storage Room", 82.55f, 212.73f, FLOOR_3F, false, false, 50.18f, 106.55f, 127.64f, 300.73f},
  {63, "Library 3F", "Library", 189.82f, 207.27f, FLOOR_3F, false, false, 128.00f, 126.18f, 244.73f, 270.91f},
  {64, "Clock Tower", "Clock Tower", 177.09f, 305.45f, FLOOR_3F, false, false, 110.18f, 277.45f, 244.73f, 332.73f},
  {65, "East Storage Room", "East Storage Room", 440.73f, 152.73f, FLOOR_3F, false, false, 397.45f, 105.45f, 495.64f, 192.00f},
  {66, "Small Storage Room", "", 475.27f, 214.55f, FLOOR_3F, false, false, 455.27f, 192.36f, 495.64f, 235.64f},
  {67, "East Stairway 3F", "", 517.09f, 129.09f, FLOOR_3F, false, false, 486.18f, 85.82f, 567.64f, 159.64f},
  {68, "Balcony", "Balcony", 522.55f, 203.64f, FLOOR_3F, false, false, 496.73f, 160.36f, 540.73f, 235.27f},
  {69, "Clock Tower 4F", "Clock Tower", 189.82f, 310.91f, FLOOR_4F, false, false, 133.45f, 277.45f, 243.27f, 332.73f},
  {70, "Secret Room", "Secret Room", 308.95f, 58.18f, FLOOR_UG_UPPER, false, false, 280.44f, 20.07f, 362.18f, 123.05f},
  {71, "Underground Stairs 2F", "Underground Stairs", 375.85f, 84.36f, FLOOR_UG_MIDDLE, false, false, 338.04f, 22.98f, 420.36f, 124.51f},
  {72, "Walkway", "", 306.04f, 152.73f, FLOOR_UG_MIDDLE, false, false, 243.78f, 105.60f, 469.53f, 158.84f},
  {73, "Machinery Room 2F", "Machinery Room", 119.85f, 144.00f, FLOOR_UG_MIDDLE, false, false, 22.40f, 58.47f, 243.78f, 315.64f},
  {74, "Operators Room", "Operators Room", 169.31f, 338.91f, FLOOR_UG_MIDDLE, false, false, 147.20f, 269.38f, 202.18f, 372.95f},
  {75, "Underground Stairs 1F", "Underground Stairs", 380.22f, 74.18f, FLOOR_UG_LOWER, false, false, 338.33f, 44.22f, 422.40f, 124.51f},
  {76, "Machinery Room 1F", "Machinery Room", 130.04f, 129.45f, FLOOR_UG_LOWER, false, false, 30.84f, 40.15f, 241.45f, 200.44f},
};

#endif
