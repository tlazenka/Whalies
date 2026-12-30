-- The taps for the first coins of level 1. Idris has written this, and proven that they bring them: make -C Idris gen
INSERT INTO step (id, coin, cue, side, waits, late) VALUES
(1, 2, 'When the whale lies still and the flames above it go out', 'left', 242, 12),
(2, 2, 'When the whale lies still and the flames above it to the left go out', 'right', 234, 12),
(3, 2, 'At the top of its second jump', 'right', 226, 12),
(4, 3, 'When the whale lies still and the flames above it go out', 'left', 242, 12),
(5, 3, 'At the top of its jump', 'left', 35, 12),
(6, 4, 'When the whale lies still and the flames above it to the left go out', 'left', 433, 6),
(7, 4, 'At the top of its jump', 'left', 35, 6),
(8, 4, 'At the top of its second jump', 'right', 108, 6),
(9, 4, 'At the top of its jump', 'left', 36, 6);
