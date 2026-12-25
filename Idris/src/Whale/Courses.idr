||| What there is in the levels, besides walls and platforms
|||
||| tools/levels.py has made this from Assets/*.tmx. Do not edit it.
module Whale.Courses

import public Whale.Levels
import public Whale.World

%default total

||| level1.tmx, level4.tmx, level1-568h.tmx, level4-568h.tmx
public export
course1 : Course
course1 = MkCourse usual level1 33 101 (161, 5487) False
  [ (35, 88), (123, 140), (32, 216) ]
  [ (112, 342), (50, 438), (104, 521), (204, 659), (147, 737), (95, 1047), (80, 1188), (160, 1303), (168, 1626),
    (241, 1701), (78, 2318), (144, 2388), (239, 2034), (78, 2801), (146, 3253), (80, 3574), (239, 4113), (110, 3922),
    (79, 4831), (127, 4912), (79, 4992), (127, 5073), (79, 5152), (79, 5292), (240, 5005), (242, 5074), (211, 5073),
    (268, 5072), (212, 5110), (239, 5109), (268, 5107), (212, 5137), (240, 5136), (269, 5137), (212, 5170),
    (241, 5170), (269, 5170), (127, 5212) ]
  [ MkFlame 47 351 Always, MkFlame 112 475 Even, MkFlame 87 475 Even, MkFlame 60 475 Even, MkFlame 141 944 Odd,
    MkFlame 170 944 Even, MkFlame 141 910 Even, MkFlame 170 910 Odd, MkFlame 95 1226 Odd, MkFlame 114 1204 Odd,
    MkFlame 114 1174 Even, MkFlame 95 1147 Even, MkFlame 143 1204 Odd, MkFlame 143 1174 Even, MkFlame 172 1204 Even,
    MkFlame 172 1174 Odd, MkFlame 199 1204 Even, MkFlame 199 1174 Odd, MkFlame 221 1226 Even, MkFlame 221 1147 Odd,
    MkFlame 208 1536 Odd, MkFlame 237 1536 Odd, MkFlame 175 2511 Even, MkFlame 240 1959 Even, MkFlame 45 2115 Always,
    MkFlame 45 2089 Always, MkFlame 45 2445 Always, MkFlame 73 2445 Always, MkFlame 101 2445 Always,
    MkFlame 239 2575 Always, MkFlame 264 2575 Always, MkFlame 239 2549 Always, MkFlame 264 2549 Always,
    MkFlame 207 2703 Odd, MkFlame 175 2351 Always, MkFlame 175 2327 Always, MkFlame 175 2303 Always,
    MkFlame 47 2703 Even, MkFlame 74 2703 Even, MkFlame 101 2703 Even, MkFlame 114 2897 Odd, MkFlame 139 2897 Even,
    MkFlame 164 2897 Even, MkFlame 139 3018 Even, MkFlame 164 3018 Odd, MkFlame 114 3092 Even, MkFlame 139 3092 Even,
    MkFlame 114 3018 Even, MkFlame 164 3092 Even, MkFlame 175 2482 Odd, MkFlame 240 1935 Odd, MkFlame 175 2541 Odd,
    MkFlame 131 1617 Always, MkFlame 131 1680 Always, MkFlame 105 1680 Always, MkFlame 105 1617 Always,
    MkFlame 79 3248 Always, MkFlame 79 3276 Always, MkFlame 79 3304 Always, MkFlame 79 3332 Always,
    MkFlame 79 3360 Always, MkFlame 79 3388 Always, MkFlame 79 3416 Always, MkFlame 79 3444 Always,
    MkFlame 79 3472 Always, MkFlame 79 3500 Always, MkFlame 79 3528 Always, MkFlame 144 3377 Always,
    MkFlame 144 3404 Always, MkFlame 144 3431 Always, MkFlame 240 3248 Always, MkFlame 240 3276 Always,
    MkFlame 240 3304 Always, MkFlame 240 3332 Always, MkFlame 56 4301 Even, MkFlame 85 4301 Even,
    MkFlame 114 4301 Always, MkFlame 143 4301 Always, MkFlame 172 4301 Always, MkFlame 201 4301 Odd,
    MkFlame 230 4301 Odd, MkFlame 259 4301 Odd, MkFlame 56 4429 Odd, MkFlame 85 4429 Even, MkFlame 114 4429 Odd,
    MkFlame 143 4429 Always, MkFlame 172 4429 Even, MkFlame 201 4429 Even, MkFlame 259 4429 Odd,
    MkFlame 230 4429 Always, MkFlame 46 4621 Odd, MkFlame 73 4621 Odd, MkFlame 100 4621 Odd, MkFlame 127 4621 Odd,
    MkFlame 154 4621 Odd, MkFlame 181 4621 Odd, MkFlame 208 4621 Odd, MkFlame 235 4621 Odd, MkFlame 262 4621 Odd ]

||| level2.tmx, level5.tmx
public export
course2 : Course
course2 = MkCourse usual level2 33 101 (5519, 374) False
  [ (35, 88), (81, 155), (2485, 193), (4103, 40), (4782, 308), (4775, 243), (4836, 352), (4836, 223), (4893, 242),
    (4934, 286), (4952, 341), (4899, 368) ]
  [ (143, 274), (399, 399), (623, 210), (880, 210), (752, 210), (559, 146), (688, 146), (816, 146), (416, 82),
    (976, 178), (1104, 241), (1295, 307), (1551, 241), (1806, 211), (2128, 241), (2223, 241), (2322, 241),
    (2418, 241), (2515, 241), (3056, 274), (3213, 368), (3984, 403), (3536, 319), (4209, 274), (4401, 274),
    (4495, 274), (4688, 274), (4591, 274), (4304, 274), (4148, 52), (4858, 293), (5041, 52), (3758, 211), (3855, 255),
    (3408, 369) ]
  [ MkFlame 101 376 Odd, MkFlame 124 376 Odd, MkFlame 143 362 Even, MkFlame 143 339 Even, MkFlame 143 316 Even,
    MkFlame 77 376 Odd, MkFlame 300 180 Odd, MkFlame 324 180 Odd, MkFlame 300 156 Odd, MkFlame 324 156 Odd,
    MkFlame 929 40 Odd, MkFlame 1040 175 Even, MkFlame 1167 239 Even, MkFlame 1040 201 Even, MkFlame 1167 265 Even,
    MkFlame 1520 367 Odd, MkFlame 1520 341 Odd, MkFlame 1583 212 Always, MkFlame 1583 238 Even,
    MkFlame 1454 439 Always, MkFlame 1717 369 Odd, MkFlame 1743 369 Odd, MkFlame 1769 369 Odd, MkFlame 1717 178 Even,
    MkFlame 1743 178 Even, MkFlame 1769 178 Even, MkFlame 1869 338 Even, MkFlame 1869 179 Odd,
    MkFlame 1934 338 Always, MkFlame 1869 363 Even, MkFlame 1997 338 Odd, MkFlame 2032 208 Odd,
    MkFlame 1390 270 Always, MkFlame 1411 252 Always, MkFlame 1584 369 Always, MkFlame 1602 388 Always,
    MkFlame 1869 153 Odd, MkFlame 1997 363 Odd, MkFlame 2006 208 Odd, MkFlame 1869 204 Odd, MkFlame 929 65 Odd,
    MkFlame 3028 304 Even, MkFlame 3028 275 Even, MkFlame 3084 275 Even, MkFlame 3084 304 Even, MkFlame 3056 304 Even,
    MkFlame 3184 401 Even, MkFlame 3184 372 Even, MkFlame 3214 401 Even, MkFlame 3242 401 Even, MkFlame 3242 372 Even,
    MkFlame 3347 275 Always, MkFlame 3184 177 Even, MkFlame 3184 148 Even, MkFlame 3214 177 Even,
    MkFlame 3242 148 Even, MkFlame 3242 177 Even, MkFlame 3695 48 Even, MkFlame 3758 113 Odd, MkFlame 3347 304 Always,
    MkFlame 3374 304 Always, MkFlame 3374 275 Always, MkFlame 3401 304 Always, MkFlame 3401 275 Always,
    MkFlame 3824 176 Even, MkFlame 3951 306 Even, MkFlame 3886 240 Odd, MkFlame 3951 331 Even, MkFlame 3951 357 Even,
    MkFlame 3886 265 Odd, MkFlame 3886 289 Odd, MkFlame 3824 201 Even, MkFlame 3824 225 Even, MkFlame 3758 137 Odd,
    MkFlame 3758 162 Odd, MkFlame 3695 75 Even, MkFlame 3695 101 Even, MkFlame 4184 368 Odd, MkFlame 4209 368 Odd,
    MkFlame 4134 176 Odd, MkFlame 4159 176 Odd, MkFlame 4184 176 Odd, MkFlame 4209 176 Odd, MkFlame 4239 53 Odd,
    MkFlame 4239 25 Always, MkFlame 4655 25 Always, MkFlame 4655 53 Even, MkFlame 4368 25 Always, MkFlame 4368 53 Odd,
    MkFlame 4532 25 Always, MkFlame 4532 53 Even, MkFlame 5120 239 Even, MkFlame 5120 212 Even, MkFlame 5200 271 Odd,
    MkFlame 5271 333 Even, MkFlame 5271 307 Even, MkFlame 5271 245 Odd, MkFlame 5271 217 Odd, MkFlame 4879 53 Odd,
    MkFlame 4879 25 Always, MkFlame 4109 368 Always, MkFlame 4084 368 Always, MkFlame 4059 368 Always,
    MkFlame 5271 188 Odd, MkFlame 271 273 Even, MkFlame 336 337 Odd, MkFlame 1041 311 Odd, MkFlame 1167 376 Always,
    MkFlame 271 249 Even, MkFlame 336 313 Odd, MkFlame 1041 337 Odd, MkFlame 1041 285 Odd, MkFlame 1167 402 Always ]

||| level3.tmx, level6.tmx, level3-568h.tmx, level6-568h.tmx
public export
course3 : Course
course3 = MkCourse usual level3 33 101 (400, 5136) False
  [ (35, 88), (141, 162), (224, 94), (243, 249), (364, 256), (264, 325), (213, 467), (265, 638), (443, 611),
    (324, 386), (479, 288), (344, 319), (533, 389), (549, 254), (268, 99), (477, 751), (372, 659), (504, 692),
    (284, 1419), (477, 1378), (463, 1515), (398, 1400), (191, 1448), (311, 1480), (146, 1510), (106, 1445),
    (370, 1586), (462, 1704), (335, 1759), (522, 1791), (570, 1591), (563, 1926), (193, 5725), (348, 1958),
    (120, 1970), (423, 1883), (489, 1859), (277, 1842), (112, 1836), (432, 2052), (135, 2080), (445, 2831),
    (242, 2785), (395, 2714), (550, 2707), (569, 3190), (210, 3166), (422, 3119), (545, 3098), (127, 2966),
    (297, 3071), (397, 2950), (554, 2954), (307, 3714), (203, 3723), (569, 3755), (490, 3747), (158, 4031),
    (587, 3887), (474, 3965), (247, 3903), (103, 3807), (77, 4082), (109, 4182), (339, 4058), (406, 4107),
    (525, 4331), (298, 4374), (202, 4243), (478, 4203), (427, 4330), (138, 4315), (313, 4249), (339, 4630),
    (439, 4583), (559, 4551), (326, 4503), (482, 4474), (146, 4405), (158, 4519), (526, 4707), (374, 5142),
    (398, 444), (329, 571), (453, 471), (411, 207), (269, 173), (209, 351), (315, 274), (140, 399), (179, 272),
    (560, 657), (522, 606), (510, 527), (161, 469), (436, 257), (177, 306), (424, 550), (191, 405), (282, 561),
    (317, 475), (277, 447), (189, 162), (550, 410), (413, 322), (537, 328), (594, 333), (545, 721), (220, 1379),
    (569, 1382), (519, 1453), (454, 1427), (400, 1470), (84, 1543), (74, 1393), (473, 1613), (382, 1672), (237, 1774),
    (576, 1729), (565, 1519), (534, 1978), (193, 5725), (391, 1993), (83, 1892), (480, 1943), (444, 1799),
    (309, 1911), (162, 1886), (557, 2079), (193, 2030), (314, 2069), (325, 2837), (164, 2825), (476, 2734),
    (494, 3144), (127, 3179), (572, 3016), (71, 3018), (388, 3043), (275, 2937), (566, 2872), (260, 3786),
    (124, 3682), (551, 3824), (413, 3695), (399, 3821), (197, 4099), (585, 3991), (332, 3963), (193, 3938),
    (441, 3891), (190, 3825), (557, 4054), (184, 4182), (396, 4044), (332, 4149), (565, 4376), (346, 4330),
    (81, 4244), (406, 4182), (388, 4409), (215, 4367), (447, 4255), (395, 4651), (367, 4564), (561, 4480),
    (208, 4552), (503, 4578), (93, 4372), (100, 4541), (86, 4694), (451, 335), (371, 596), (533, 466), (343, 207),
    (542, 196), (162, 334), (299, 362), (66, 296), (142, 269), (524, 755), (578, 593), (570, 511), (486, 575),
    (92, 82), (154, 95), (93, 118), (39, 178), (-35, 5573), (77, 245), (101, 274), (74, 196), (135, 82), (100, 200) ]
  [ (272, 560), (48, 432), (528, 528), (208, 688), (112, 752), (80, 1040), (112, 1136), (528, 1328), (144, 1712),
    (432, 1680), (80, 2320), (144, 2384), (208, 2032), (208, 2800), (144, 3248), (144, 3568), (240, 4112),
    (112, 3920), (304, 4816), (144, 4912), (80, 5008), (240, 5005), (240, 5104), (211, 5073), (272, 5072),
    (208, 5104), (336, 5072), (240, 5072), (208, 5136), (240, 5136), (208, 5168), (240, 5168), (336, 5168),
    (208, 1040), (592, 432), (112, 528), (432, 688), (432, 1040), (272, 1104), (528, 1136), (112, 1328), (496, 1709),
    (208, 1680), (560, 2320), (496, 2384), (432, 2032), (432, 2800), (496, 3248), (496, 3568), (400, 4112),
    (528, 3920), (336, 4816), (496, 4912), (560, 5008), (400, 5008), (368, 5072), (400, 5104), (336, 5104),
    (304, 5072), (368, 5104), (336, 5136), (304, 5104), (304, 5136), (272, 5136), (368, 5168), (272, 5168),
    (304, 5168), (368, 1104), (560, 1040), (272, 1040), (368, 560), (528, 752), (368, 1040), (400, 5072), (400, 5168),
    (272, 5104), (432, 5168), (432, 5136), (432, 5104), (432, 5072) ]
  [ MkFlame 300 628 Even, MkFlame 332 500 Even, MkFlame 364 500 Even, MkFlame 236 500 Even, MkFlame 140 948 Odd,
    MkFlame 236 948 Even, MkFlame 140 916 Even, MkFlame 236 916 Odd, MkFlame 44 1236 Odd, MkFlame 108 1204 Odd,
    MkFlame 108 1172 Even, MkFlame 44 1140 Even, MkFlame 140 1204 Odd, MkFlame 140 1172 Even, MkFlame 172 1204 Even,
    MkFlame 172 1172 Odd, MkFlame 236 1204 Even, MkFlame 236 1172 Odd, MkFlame 268 1236 Even, MkFlame 268 1140 Odd,
    MkFlame 236 1524 Odd, MkFlame 492 1524 Odd, MkFlame 172 2516 Even, MkFlame 236 1972 Even, MkFlame 140 2068 Always,
    MkFlame 140 2036 Always, MkFlame 44 2452 Always, MkFlame 76 2452 Always, MkFlame 108 2452 Always,
    MkFlame 236 2580 Always, MkFlame 268 2580 Always, MkFlame 236 2548 Always, MkFlame 268 2548 Always,
    MkFlame 207 2703 Odd, MkFlame 172 2356 Always, MkFlame 172 2324 Always, MkFlame 172 2292 Always,
    MkFlame 44 2708 Even, MkFlame 76 2708 Even, MkFlame 108 2708 Even, MkFlame 76 2900 Odd, MkFlame 172 2900 Even,
    MkFlame 236 2900 Even, MkFlame 140 3028 Even, MkFlame 172 3028 Odd, MkFlame 108 3092 Even, MkFlame 140 3092 Even,
    MkFlame 108 3028 Even, MkFlame 172 3092 Even, MkFlame 172 2484 Odd, MkFlame 236 1940 Odd, MkFlame 172 2548 Odd,
    MkFlame 172 1620 Always, MkFlame 268 1620 Always, MkFlame 44 1684 Always, MkFlame 108 1620 Always,
    MkFlame 76 3252 Always, MkFlame 76 3284 Always, MkFlame 76 3316 Always, MkFlame 556 3572 Always,
    MkFlame 76 3380 Always, MkFlame 76 3572 Always, MkFlame 76 3412 Always, MkFlame 76 3444 Always,
    MkFlame 76 3476 Always, MkFlame 76 3508 Always, MkFlame 76 3540 Always, MkFlame 140 3380 Always,
    MkFlame 140 3412 Always, MkFlame 140 3444 Always, MkFlame 236 3252 Always, MkFlame 236 3284 Always,
    MkFlame 236 3316 Always, MkFlame 236 3348 Always, MkFlame 44 4308 Even, MkFlame 76 4308 Even,
    MkFlame 108 4308 Always, MkFlame 140 4308 Always, MkFlame 172 4308 Always, MkFlame 204 4308 Odd,
    MkFlame 236 4308 Odd, MkFlame 268 4308 Odd, MkFlame 44 4500 Odd, MkFlame 76 4436 Even, MkFlame 108 4436 Odd,
    MkFlame 140 4436 Always, MkFlame 300 4564 Even, MkFlame 204 4436 Even, MkFlame 268 4436 Odd,
    MkFlame 236 4436 Always, MkFlame 44 4564 Odd, MkFlame 76 4596 Odd, MkFlame 108 4628 Odd, MkFlame 300 4468 Odd,
    MkFlame 140 4628 Odd, MkFlame 172 4596 Odd, MkFlame 204 4564 Odd, MkFlame 236 4532 Odd, MkFlame 268 4500 Odd,
    MkFlame 592 626 Always, MkFlame 44 628 Always, MkFlame 300 500 Even, MkFlame 268 500 Even, MkFlame 396 500 Even,
    MkFlame 492 948 Odd, MkFlame 396 948 Even, MkFlame 492 916 Even, MkFlame 396 916 Odd, MkFlame 588 1236 Odd,
    MkFlame 524 1204 Odd, MkFlame 524 1172 Even, MkFlame 588 1140 Even, MkFlame 492 1204 Odd, MkFlame 492 1172 Even,
    MkFlame 460 1204 Even, MkFlame 460 1172 Odd, MkFlame 396 1204 Even, MkFlame 396 1172 Odd, MkFlame 364 1236 Even,
    MkFlame 364 1140 Odd, MkFlame 140 1524 Odd, MkFlame 396 1524 Odd, MkFlame 460 2516 Even, MkFlame 396 1972 Even,
    MkFlame 492 2068 Always, MkFlame 492 2036 Always, MkFlame 588 2452 Always, MkFlame 556 2452 Always,
    MkFlame 524 2452 Always, MkFlame 396 2580 Always, MkFlame 364 2580 Always, MkFlame 396 2548 Always,
    MkFlame 364 2548 Always, MkFlame 428 2708 Odd, MkFlame 460 2356 Always, MkFlame 460 2324 Always,
    MkFlame 460 2292 Always, MkFlame 588 2708 Even, MkFlame 556 2708 Even, MkFlame 524 2708 Even,
    MkFlame 556 2900 Odd, MkFlame 460 2900 Even, MkFlame 396 2900 Even, MkFlame 492 3028 Even, MkFlame 460 3028 Odd,
    MkFlame 524 3092 Even, MkFlame 492 3092 Even, MkFlame 524 3028 Even, MkFlame 460 3092 Even, MkFlame 460 2484 Odd,
    MkFlame 396 1940 Odd, MkFlame 460 2548 Odd, MkFlame 460 1620 Always, MkFlame 364 1620 Always,
    MkFlame 588 1684 Always, MkFlame 524 1620 Always, MkFlame 556 3252 Always, MkFlame 556 3284 Always,
    MkFlame 556 3316 Always, MkFlame 76 3348 Always, MkFlame 556 3348 Always, MkFlame 556 3380 Always,
    MkFlame 556 3412 Always, MkFlame 556 3444 Always, MkFlame 556 3476 Always, MkFlame 556 3508 Always,
    MkFlame 556 3540 Always, MkFlame 492 3380 Always, MkFlame 492 3412 Always, MkFlame 492 3444 Always,
    MkFlame 396 3252 Always, MkFlame 396 3284 Always, MkFlame 396 3316 Always, MkFlame 396 3348 Always,
    MkFlame 588 4308 Even, MkFlame 556 4308 Even, MkFlame 524 4308 Always, MkFlame 492 4308 Always,
    MkFlame 460 4308 Always, MkFlame 428 4308 Odd, MkFlame 396 4308 Odd, MkFlame 364 4308 Odd, MkFlame 588 4500 Odd,
    MkFlame 556 4436 Even, MkFlame 524 4436 Odd, MkFlame 492 4436 Always, MkFlame 332 4564 Even,
    MkFlame 428 4436 Even, MkFlame 364 4436 Odd, MkFlame 396 4436 Always, MkFlame 588 4564 Odd, MkFlame 556 4596 Odd,
    MkFlame 524 4628 Odd, MkFlame 492 4628 Odd, MkFlame 460 4596 Odd, MkFlame 428 4564 Odd, MkFlame 396 4532 Odd,
    MkFlame 364 4500 Odd, MkFlame 332 4468 Odd, MkFlame 592 626 Always, MkFlame 332 628 Even, MkFlame 332 3892 Even,
    MkFlame 300 3924 Even, MkFlame 332 3924 Even, MkFlame 300 3892 Even, MkFlame 44 3252 Always,
    MkFlame 588 3252 Always, MkFlame 44 2132 Always, MkFlame 76 2132 Always, MkFlame 556 2132 Always,
    MkFlame 588 2132 Always, MkFlame 332 3412 Always, MkFlame 300 3412 Always, MkFlame 236 3380 Always,
    MkFlame 396 3380 Always ]

||| level2-568h.tmx, level5-568h.tmx
public export
course2Tall : Course
course2Tall = MkCourse usual level2Tall 33 165 (5519, 438) False
  [ (35, 152), (81, 219), (2485, 257), (4103, 104), (4782, 372), (4775, 307), (4836, 416), (4836, 287), (4893, 306),
    (4934, 350), (4952, 405), (4899, 432) ]
  [ (143, 338), (399, 463), (623, 274), (880, 274), (752, 274), (559, 210), (688, 210), (816, 210), (416, 146),
    (976, 242), (1104, 305), (1295, 371), (1551, 305), (1806, 275), (2128, 305), (2223, 305), (2322, 305),
    (2418, 305), (2515, 305), (3056, 338), (3213, 432), (3984, 467), (3536, 383), (4209, 338), (4401, 338),
    (4495, 338), (4688, 338), (4591, 338), (4304, 338), (4148, 116), (4858, 357), (5041, 116), (3758, 275),
    (3855, 319), (3408, 433) ]
  [ MkFlame 101 440 Odd, MkFlame 124 440 Odd, MkFlame 143 426 Even, MkFlame 143 403 Even, MkFlame 143 380 Even,
    MkFlame 77 440 Odd, MkFlame 300 244 Odd, MkFlame 324 244 Odd, MkFlame 300 220 Odd, MkFlame 324 220 Odd,
    MkFlame 929 104 Odd, MkFlame 1040 239 Even, MkFlame 1167 303 Even, MkFlame 1040 265 Even, MkFlame 1167 329 Even,
    MkFlame 1520 431 Odd, MkFlame 1520 405 Odd, MkFlame 1583 276 Always, MkFlame 1583 302 Even,
    MkFlame 1454 503 Always, MkFlame 1717 433 Odd, MkFlame 1743 433 Odd, MkFlame 1769 433 Odd, MkFlame 1717 242 Even,
    MkFlame 1743 242 Even, MkFlame 1769 242 Even, MkFlame 1869 402 Even, MkFlame 1869 243 Odd,
    MkFlame 1934 402 Always, MkFlame 1869 427 Even, MkFlame 1997 402 Odd, MkFlame 2032 272 Odd,
    MkFlame 1390 334 Always, MkFlame 1411 316 Always, MkFlame 1584 433 Always, MkFlame 1602 452 Always,
    MkFlame 1869 217 Odd, MkFlame 1997 427 Odd, MkFlame 2006 272 Odd, MkFlame 1869 268 Odd, MkFlame 929 129 Odd,
    MkFlame 3028 368 Even, MkFlame 3028 339 Even, MkFlame 3084 339 Even, MkFlame 3084 368 Even, MkFlame 3056 368 Even,
    MkFlame 3184 465 Even, MkFlame 3184 436 Even, MkFlame 3214 465 Even, MkFlame 3242 465 Even, MkFlame 3242 436 Even,
    MkFlame 3347 339 Always, MkFlame 3184 241 Even, MkFlame 3184 212 Even, MkFlame 3214 241 Even,
    MkFlame 3242 212 Even, MkFlame 3242 241 Even, MkFlame 3695 112 Even, MkFlame 3758 177 Odd,
    MkFlame 3347 368 Always, MkFlame 3374 368 Always, MkFlame 3374 339 Always, MkFlame 3401 368 Always,
    MkFlame 3401 339 Always, MkFlame 3824 240 Even, MkFlame 3951 370 Even, MkFlame 3886 304 Odd,
    MkFlame 3951 395 Even, MkFlame 3951 421 Even, MkFlame 3886 329 Odd, MkFlame 3886 353 Odd, MkFlame 3824 265 Even,
    MkFlame 3824 289 Even, MkFlame 3758 201 Odd, MkFlame 3758 226 Odd, MkFlame 3695 139 Even, MkFlame 3695 165 Even,
    MkFlame 4184 432 Odd, MkFlame 4209 432 Odd, MkFlame 4134 240 Odd, MkFlame 4159 240 Odd, MkFlame 4184 240 Odd,
    MkFlame 4209 240 Odd, MkFlame 4239 117 Odd, MkFlame 4239 89 Always, MkFlame 4655 89 Always, MkFlame 4655 117 Even,
    MkFlame 4368 89 Always, MkFlame 4368 117 Odd, MkFlame 4532 89 Always, MkFlame 4532 117 Even,
    MkFlame 5120 303 Even, MkFlame 5120 276 Even, MkFlame 5200 335 Odd, MkFlame 5271 397 Even, MkFlame 5271 371 Even,
    MkFlame 5271 309 Odd, MkFlame 5271 281 Odd, MkFlame 4879 117 Odd, MkFlame 4879 89 Always, MkFlame 4109 432 Always,
    MkFlame 4084 432 Always, MkFlame 4059 432 Always, MkFlame 5271 252 Odd, MkFlame 271 337 Even, MkFlame 336 401 Odd,
    MkFlame 1041 375 Odd, MkFlame 1167 440 Always, MkFlame 271 313 Even, MkFlame 336 377 Odd, MkFlame 1041 401 Odd,
    MkFlame 1041 349 Odd, MkFlame 1167 466 Always ]
