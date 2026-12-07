# Lösungsweg

Weg je Level in Spielreihenfolge (Karte 3544). Wie gefahren wird, steht in [durchspielen.md](durchspielen.md).

Belege:

- **gefahren**: die Routendatei gewinnt das Level im Test `playthrough_campaign`; die Schritte unten sind aus diesem Lauf abgelesen.
- **aus Daten gelesen**: Angaben aus der WWD-Datei des Levels (`tools/route/dump.cpp`), kein Weg belegt.
- **aus Komplettlösung**: Teile des Wegs folgen einer veröffentlichten Lösung (Quelle beim Level, in eigenen Worten). Gefahren ist er trotzdem nur, wenn die Route im Test gewinnt.

Bis Level 6 hat der Wegsucher die Wege gefunden, bei Level 2 und 4 mit einem Anfang von Hand, bei Level 5 mit dem Rest nach einer Komplettlösung. Level 7 bis 14 sind nach Komplettlösungen gefahren (Level 11 mit Suche für den Anfang). Sie enthalten Umwege; sie belegen, dass das Level gewinnbar ist, nicht den kürzesten oder gedachten Weg. Koordinaten sind Kacheln (Spalte, Zeile).

## Training 1

Gefahren. Karte 32x32, 1 eigene Gruntz, 0 Gegner, Fort (19,28), Warpstein (25,28).

1. Grunt 1 zu Schalter SWITCH_CHECK (24,20)
2. Grunt 1 zu WARPSTONEZ1 (25,28)
3. Grunt 1 zu Fort (18,27)

## Training 2

Gefahren. Karte 32x32, 1 eigene Gruntz, 0 Gegner, Fort (22,20), Warpstein (26,19).

1. Grunt 1 zu GAUNTLETZ (4,17)
2. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (6,13)
3. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (6,7)
4. Grunt 1 zu Schalter SWITCH_CHECK (21,7)
5. Grunt 1 (GOOBER) auf Grunt-Pfütze (11,2)
6. Grunt 1 (GOOBER) auf Grunt-Pfütze (8,4)
7. Grunt 1 (GOOBER) auf Grunt-Pfütze (17,4)
8. Grunt 1 (GOOBER) auf Grunt-Pfütze (11,6)
9. Grunt 1 zu Schalter SWITCH_CHECK (21,7)
10. neuen Grunt auf den Erschaffungspunkt (15,2)
11. Grunt 2 zu Schalter SWITCH_CHECK (21,6)
12. Grunt 1 zu SHOVEL (24,16)
13. Grunt 1 (SHOVEL) auf Loch (23,17)
14. Grunt 1 (SHOVEL) auf Loch (27,12)
15. Grunt 1 (SHOVEL) auf Loch (24,17)
16. Grunt 1 zu WARPSTONEZ1 (26,19)
17. Grunt 1 zu Fort (21,19)

## Training 3

Gefahren. Karte 32x32, 1 eigene Gruntz, 2 Gegner, Fort (7,26), Warpstein (10,27).

1. Grunt 1 zu MEGAPHONEZ (9,14)
2. Grunt 1 bekommt aus der Maschine GAUNTLETZ
3. Grunt 1 greift Gegner 2 an (PostGuard) bei (23,11)
4. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (26,22)
5. Grunt 1 zu Schalter SWITCH_CHECK (14,27)
6. Grunt 1 zu WARPSTONEZ3 (10,27)
7. Grunt 1 zu Fort (6,25)

## Training 4

Gefahren. Karte 32x32, 3 eigene Gruntz, 0 Gegner, Fort (21,25), Warpstein (20,30), Kontrollpunkte verlangen GAUNTLETZ, WARPSTONE.

1. Grunt 1 zu Schalter SWITCH_GSTEP (10,28)
2. Grunt 1 zu Schalter SWITCH_GHOLD (3,27)
3. Grunt 2 zu Schalter SWITCH_ONE (3,19)
4. Grunt 2 zu Schalter SWITCH_BHOLD (9,20)
5. Grunt 1 zu Schalter SWITCH_BSTEP (7,12)
6. Grunt 1 zu Schalter SWITCH_ORANGE (19,6)
7. Grunt 1 zu Schalter SWITCH_ONE (18,1)
8. Grunt 1 zu Schalter SWITCH_ORANGE (19,6)
9. Grunt 1 zu Schalter SWITCH_ONE (23,6)
10. Grunt 1 zu Schalter SWITCH_ORANGE (18,7)
11. Grunt 1 zu Schalter SWITCH_ONE (18,11)
12. Grunt 1 zu Schalter SWITCH_TIME (28,7)
13. Grunt 1 zu Schalter SWITCH_ONE (27,14)
14. Grunt 1 zu Schalter SWITCH_YSTEP (29,16)
15. Grunt 1 zu Schalter SWITCH_TIME_LO (28,7)
16. Grunt 2 zu Schalter SWITCH_ONE_LO (3,19)
17. Grunt 1 zu Schalter SWITCH_CHECK (27,27)
18. Grunt 1 zu GAUNTLETZ (30,30)
19. Grunt 1 zu Schalter SWITCH_CHECK (24,27)
20. Grunt 1 zu WARPSTONEZ4 (20,30)
21. Grunt 1 zu Schalter SWITCH_CHECK (22,30)
22. Grunt 1 zu Fort (20,24)

## Level 1

Gefahren. Karte 32x32, 2 eigene Gruntz, 1 Gegner, Fort (29,27), Warpstein (9,21), Kontrollpunkte verlangen GAUNTLETZ.

1. Grunt 1 zu Schalter SWITCH_BSTEP (20,13)
2. Grunt 1 zu GAUNTLETZ (27,10)
3. Grunt 1 zu Schalter SWITCH_CHECK (20,2)
4. Grunt 1 zu Schalter SWITCH_BSTEP (20,13)
5. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,16)
6. Grunt 1 (GAUNTLETZ) auf Riesenfels (8,24)
7. Grunt 1 zu WARPSTONEZ1 (9,21)
8. Grunt 1 zu Fort (28,26)

## Level 2

Gefahren. Karte 32x32, 2 eigene Gruntz, 3 Gegner, Fort (26,27), Warpstein (17,2), Kontrollpunkte verlangen SHOVEL, WARPSTONE, Gefahren und Technik: RollingBall.

1. Grunt 1 zu SHOVEL (5,2)
2. Grunt 2 zu Schalter SWITCH_BHOLD (5,6)
3. Grunt 1 zu Schalter SWITCH_BSTEP (5,10)
4. Grunt 2 zu HEALTH2 (9,12)
5. Grunt 2 greift Gegner 3 an (Defender) bei (5,24)
6. Grunt 1 zu Schalter SWITCH_CHECK (8,28)
7. Grunt 2 zu HEALTH1 (15,25)
8. Grunt 1 (SHOVEL) auf Loch (14,15)
9. Grunt 2 greift Gegner 4 an (Defender) bei (14,15)
10. Grunt 2 zu GAUNTLETZ (16,3)
11. Grunt 2 (GAUNTLETZ) auf Fels oder Ziegel (17,2)
12. Grunt 2 zu WARPSTONEZ2 (17,2)
13. Grunt 1 zu Schalter SWITCH_CHECK (20,3)
14. Grunt 2 zu Schalter SWITCH_CHECK (20,4)
15. Grunt 1 zu Schalter SWITCH_BSTEP (29,21)
16. Grunt 2 zu Fort (25,26)

## Level 3

Gefahren. Karte 32x32, 2 eigene Gruntz, 4 Gegner, Fort (2,28), Warpstein (1,9), Kontrollpunkte verlangen GAUNTLETZ, GOKART, SHOVEL, Gefahren und Technik: RollingBall.

1. Grunt 1 zu GAUNTLETZ (11,3)
2. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,3)
3. Grunt 2 zu SHOVEL (29,3)
4. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (24,6)
5. Grunt 1 zu Schalter SWITCH_YHOLD (29,10)
6. Grunt 2 (SHOVEL) auf Loch (24,10)
7. Grunt 2 (SHOVEL) auf Loch (24,11)
8. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (28,2)
9. Grunt 2 (SHOVEL) auf Loch (25,11)
10. Grunt 2 zu Schalter SWITCH_GHOLD (27,18)
11. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (22,20)
12. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,2)
13. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (21,20)
14. Grunt 1 zu Schalter SWITCH_BSTEP (25,24)
15. Grunt 1 zu Schalter SWITCH_CHECK (20,27)
16. Grunt 2 zu Schalter SWITCH_CHECK (22,27)
17. Grunt 1 zu Schalter SWITCH_ONE (8,30)
18. Grunt 2 zu Schalter SWITCH_BSTEP (25,24)
19. Grunt 1 (GAUNTLETZ) auf Riesenfels (5,9)
20. Grunt 1 zu HEALTH1 (6,8)
21. Grunt 2 zu Schalter SWITCH_CHECK (2,7)
22. Grunt 2 zu GOKART (6,3)
23. Grunt 2 zu Schalter SWITCH_CHECK (2,7)
24. Grunt 1 zu Schalter SWITCH_CHECK (3,8)
25. Grunt 1 zu WARPSTONEZ3 (1,9)
26. Grunt 1 zu Schalter SWITCH_CHECK_LO (3,8)
27. Grunt 2 (SHOVEL) auf Loch (3,22)
28. Grunt 1 zu Fort (1,27)

## Level 4

Gefahren. Karte 32x32, 1 eigene Gruntz, 5 Gegner, Fort (3,4), Warpstein (22,11), Kontrollpunkte verlangen GAUNTLETZ, WARPSTONE, Gefahren und Technik: RollingBall, Teleporter.

1. Grunt 1 zu GOOBER (8,19)
2. Grunt 1 greift Gegner 2 an (Defender) bei (9,19)
3. Grunt 1 (GOOBER) auf Grunt-Pfütze (7,19)
4. Grunt 1 (GOOBER) auf Grunt-Pfütze (17,19)
5. Grunt 1 (GOOBER) auf Grunt-Pfütze (16,16)
6. Grunt 1 (GOOBER) auf Grunt-Pfütze (9,19)
7. neuen Grunt auf den Erschaffungspunkt (9,19)
8. Grunt 1 zu HEALTH2 (17,16)
9. Grunt 7 zu CLUB (13,15)
10. Grunt 1 zu Schalter SWITCH_YSTEP (17,20)
11. Grunt 1 greift Gegner 3 an (Defender) bei (5,26)
12. Grunt 1 zu Schalter SWITCH_GHOLD (18,30)
13. Grunt 7 zu Schalter SWITCH_YSTEP (17,20)
14. Grunt 7 zu MEGAPHONEZ (28,29)
15. Grunt 1 bekommt aus der Maschine GAUNTLETZ
16. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (26,27)
17. Grunt 7 zu Schalter SWITCH_GHOLD (23,27)
18. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (26,22)
19. Grunt 1 zu Schalter SWITCH_GHOLD (24,27)
20. Grunt 1 zu HEALTH1 (25,23)
21. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (8,29)
22. Grunt 1 zu Schalter SWITCH_GHOLD (24,27)
23. Grunt 7 zu Schalter SWITCH_GHOLD (24,27)
24. Grunt 7 zu Schalter SWITCH_GHOLD (23,27)
25. Grunt 1 zu Schalter SWITCH_SECRET (16,11)
26. Grunt 7 zu Schalter SWITCH_GHOLD (23,27)
27. Grunt 1 zu WARPSTONEZ4 (22,11)
28. Grunt 1 zu Schalter SWITCH_SECRET_LO (16,11)
29. Grunt 1 zu Schalter SWITCH_ONE (26,14)
30. Grunt 7 zu Schalter SWITCH_CHECK (29,12)
31. Grunt 1 zu Schalter SWITCH_CHECK (28,12)
32. Grunt 1 zu GOKART (16,6)
33. Grunt 1 zu Schalter SWITCH_MANY (20,5)
34. Grunt 7 zu Schalter SWITCH_MANY (20,3)
35. Grunt 1 zu Schalter SWITCH_MANY_LO (20,3)
36. Grunt 7 zu Schalter SWITCH_GHOLD (24,27)
37. Grunt 1 zu MEGAPHONEZ (25,2)
38. Grunt 1 zu Schalter SWITCH_MANY (20,3)
39. Grunt 7 bekommt aus der Maschine GOOBER
40. Grunt 7 (GOOBER) auf Grunt-Pfütze (29,2)
41. Grunt 7 (GOOBER) auf Grunt-Pfütze (24,6)
42. Grunt 7 (GOOBER) auf Grunt-Pfütze (8,25)
43. Grunt 7 (GOOBER) auf Grunt-Pfütze (28,4)
44. Grunt 1 zu Schalter SWITCH_MANY (20,3)
45. Grunt 7 zu Schalter SWITCH_MANY (20,5)
46. neuen Grunt auf den Erschaffungspunkt (28,1)
47. Grunt 8 zu Schalter SWITCH_BSTEP (17,4)
48. Grunt 1 zu MEGAPHONEZ (7,4)
49. Grunt 7 bekommt aus der Maschine GAUNTLETZ
50. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (5,4) (2-mal)
51. Grunt 1 zu Fort (2,3)

## Level 5

Gefahren, zum Teil aus Komplettlösung (https://gooroosgruntz.info/2Gr1.html). Karte 38x38, 2 eigene Gruntz, 9 Gegner, Fort (33,31), Warpstein (35,24), Kontrollpunkte verlangen GAUNTLETZ, SHOVEL, 5 selbstschaltende Kacheln, Gefahren und Technik: RollingBall.

1. Grunt 1 zu GAUNTLETZ (22,17)
2. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (23,26)
3. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (10,35)
4. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (14,29)
5. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (11,35)
6. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (13,29)
7. Grunt 1 zu Schalter SWITCH_BHOLD (4,35)
8. Grunt 1 zu HEALTH1 (13,29)
9. Grunt 2 zu Schalter SWITCH_BHOLD (4,35)
10. Grunt 1 zu Schalter SWITCH_BHOLD (4,35)
11. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (23,26)
12. Grunt 1 zu HEALTH1 (23,26)
13. Grunt 2 zu Schalter SWITCH_YSTEP (4,20)
14. Grunt 1 zu Schalter SWITCH_BHOLD (4,35)
15. Grunt 1 zu MEGAPHONEZ (2,13)
16. Grunt 1 zu Schalter SWITCH_GSTEP (4,17)
17. Grunt 2 bekommt aus der Maschine SHOVEL
18. Grunt 2 (SHOVEL) auf Loch (7,8)
19. Grunt 1 zu Schalter SWITCH_CHECK (16,4)
20. Grunt 2 zu Schalter SWITCH_CHECK (14,6)
21. Grunt 1 zu HEALTH2 (17,5)
22. Grunt 1 zu HEALTH1 (15,7)
23. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (11,10)
24. Grunt 2 zu Schalter SWITCH_CHECK_LO (16,4)
25. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (11,12)
26. Grunt 1 zu Schalter SWITCH_CHECK_LO (16,4)
27. Grunt 1 greift Gegner 4 an (Defender, GAUNTLETZ) bei (22,9)
28. Grunt 2 (SHOVEL) auf Loch (22,11)
29. Grunt 1 zu Schalter SWITCH_ONE (23,11)
30. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (24,7) (2-mal)
31. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,2) (2-mal)
32. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (36,7)
33. Grunt 1 zu HEALTH1 (36,7)
34. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,6)
35. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (21,4)
36. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (25,1)
37. Grunt 1 zu HEALTH1 (25,1)
38. Grunt 1 greift Gegner 10 an (Defender) bei (34,7)
39. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,1)
40. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (21,4)
41. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (36,5)
42. Grunt 2 zu Grunt-Pfütze (33,13)
43. Grunt 1 zu Grunt-Pfütze (33,13)
44. Grunt 1 greift Gegner 7 an (DumbChaser) bei (32,28)
45. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (33,29)
46. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (34,23)
47. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (35,23)
48. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (34,33)
49. Grunt 2 zu WARPSTONEZ1 (35,24)
50. Grunt 2 zu Fort (33,31)

## Level 6

Gefahren. Karte 38x38, 2 eigene Gruntz, 10 Gegner, Fort (7,35), Warpstein (11,16), Kontrollpunkte verlangen GAUNTLETZ, SHOVEL, WARPSTONE, 3 selbstschaltende Kacheln, Gefahren und Technik: RollingBall.

1. Grunt 1 zu MEGAPHONEZ (27,20)
2. Grunt 1 bekommt aus der Maschine SHOVEL
3. Grunt 1 (SHOVEL) auf Loch (26,27)
4. Grunt 7 zu Erdhügel (26,27)
5. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (24,34)
6. Grunt 7 zu Schalter SWITCH_CHECK (27,15)
7. Grunt 1 zu Erdhügel (26,27)
8. Grunt 1 zu Schalter SWITCH_CHECK (27,16)
9. Grunt 1 greift Gegner 4 an (SmartChaser, SHIELD) bei (34,7)
10. Grunt 1 (SHOVEL) auf Loch (28,10)
11. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (32,4)
12. Grunt 1 zu HEALTH1 (35,15)
13. Grunt 1 greift Gegner 8 an (Defender) bei (34,14)
14. Grunt 1 (SHOVEL) auf Loch (30,12)
15. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (33,3)
16. Grunt 7 zu Schalter SWITCH_ONE (19,3)
17. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (31,5)
18. Grunt 1 zu HEALTH1 (31,5)
19. Grunt 1 zu Schalter SWITCH_YHOLD (30,13)
20. Grunt 7 greift Gegner 9 an (Defender, SWORD) bei (25,2)
21. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (19,5)
22. Grunt 7 zu Schalter SWITCH_BSTEP (13,6)
23. Grunt 7 zu Schalter SWITCH_BSTEP (10,9)
24. Grunt 7 zu JACKINTHEBOX (7,6)
25. Grunt 7 zu HEALTH1 (6,11)
26. Grunt 1 zu Schalter SWITCH_CHECK (2,10)
27. Grunt 1 zu Schalter SWITCH_ONE (19,3)
28. Grunt 1 zu Schalter SWITCH_YHOLD (30,13)
29. Grunt 1 zu Schalter SWITCH_CHECK (2,10)
30. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (18,10)
31. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (18,11)
32. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (20,5)
33. Grunt 1 (SHOVEL) auf Erdhügel (28,10)
34. Grunt 1 zu Schalter SWITCH_ONE (19,3)
35. Grunt 7 zu Grunt-Pfütze (25,2)
36. Grunt 1 (SHOVEL) auf Loch (28,10)
37. Grunt 1 (SHOVEL) auf Erdhügel (30,12)
38. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (18,5)
39. Grunt 7 zu Schalter SWITCH_BSTEP (10,9)
40. Grunt 1 (SHOVEL) auf Loch (30,12)
41. Grunt 1 zu Schalter SWITCH_CHECK (2,10)
42. Grunt 1 greift Gegner 11 an (Defender, SWORD) bei (27,4)
43. Grunt 1 zu Schalter SWITCH_CHECK_LO (27,16)
44. Grunt 1 zu Schalter SWITCH_CHECK (2,10)
45. Grunt 7 zu BRICK (19,7)
46. Grunt 7 (BRICK) auf  (26,8)
47. Grunt 7 zu WARPSTONEZ2 (11,16)
48. Grunt 7 zu Schalter SWITCH_CHECK (2,10)
49. Grunt 1 zu GAUNTLETZ (26,9) (2-mal)
50. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (26,8)
51. Grunt 1 zu Schalter SWITCH_YHOLD (30,13)
52. Grunt 1 zu Erdhügel (30,12)
53. Grunt 1 zu Erdhügel (28,10)
54. Grunt 7 zu Schalter SWITCH_BSTEP (10,9)
55. Grunt 7 zu Schalter SWITCH_CHECK (3,10)
56. Grunt 1 zu Schalter SWITCH_CHECK (2,10) (2-mal)
57. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,14)
58. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (2,14) (3-mal)
59. Grunt 7 gibt Spielzeug JACKINTHEBOX (3,15)
60. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (2,17) (3-mal)
61. Grunt 7 zu Schalter SWITCH_CHECK_LO (3,10)
62. Grunt 1 zu Schalter SWITCH_CHECK_LO (2,10)
63. Grunt 7 zu Schalter SWITCH_CHECK_LO (3,10)
64. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,17) (3-mal)
65. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,14)
66. Grunt 7 zu Schalter SWITCH_CHECK_LO (2,10)
67. Grunt 1 zu Schalter SWITCH_CHECK_LO (3,10)
68. Grunt 1 greift Gegner 6 an (Brick, BRICK) bei (3,18)
69. Grunt 7 zu Schalter SWITCH_CHECK_LO (3,10)
70. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (4,14)
71. Grunt 7 zu Schalter SWITCH_CHECK_LO (3,10)
72. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,14)
73. Grunt 1 zu Grunt-Pfütze (3,15)
74. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,14)
75. Grunt 7 zu Schalter SWITCH_BSTEP (10,25) (2-mal)
76. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,14)
77. Grunt 1 zu Schalter SWITCH_BSTEP (10,25) (3-mal)
78. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (4,14) (2-mal)
79. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (2,17) (2-mal)
80. Grunt 1 zu Schalter SWITCH_CHECK_LO (3,10)
81. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (4,17) (3-mal)
82. Grunt 1 zu Schalter SWITCH_CHECK_LO (3,10)
83. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (6,33)
84. Grunt 7 zu Fort (6,34)

## Level 7

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/2Gr3.html). Karte 38x38, 2 eigene Gruntz, 12 Gegner, Fort (34,34), Warpstein (28,34), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, 9 selbstschaltende Kacheln.

Abweichung: Der Bomber wird nur ausgelöst und umgangen; in die Eisfläche vor Münze 6 wird er nicht gelockt (die Münze zählt nicht zum Sieg). Münzen und Geheimnisse sind ausgelassen.

1. Grunt 1 zu MEGAPHONEZ (35,22)
2. Grunt 1 bekommt aus der Maschine GAUNTLETZ
3. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (32,14)
4. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (28,13)
5. Grunt 2 zu GOOBER (28,13)
6. Grunt 1 zu Schalter SWITCH_GSTEP (22,4)
7. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (23,8)
8. Grunt 1 zu Schalter SWITCH_CHECK (20,11)
9. Grunt 2 (GOOBER) auf Grunt-Pfütze (30,12)
10. Grunt 2 (GOOBER) auf Grunt-Pfütze (35,14)
11. Grunt 2 zu Schalter SWITCH_CHECK (21,11)
12. Grunt 1 greift Gegner 6 an (Defender, GOOBER) bei (20,15)
13. Grunt 2 (GOOBER) auf Grunt-Pfütze (17,10)
14. Grunt 2 (GOOBER) auf Grunt-Pfütze (20,14)
15. Grunt 2 zu Schalter SWITCH_MANY (18,16)
16. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (22,15)
17. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (22,16)
18. Grunt 1 zu Schalter SWITCH_MANY (23,16)
19. neuen Grunt auf den Erschaffungspunkt (26,10)
20. Grunt 15 zu Schalter SWITCH_ONE (11,2)
21. Grunt 1 (GAUNTLETZ) auf Riesenfels (13,12)
22. Grunt 1 zu Schalter SWITCH_GSTEP (12,12)
23. Grunt 2 zu Schalter SWITCH_CHECK (6,9)
24. Grunt 1 zu Schalter SWITCH_CHECK (6,10)
25. Grunt 1 greift Gegner 8 an (SmartChaser, GOOBER) bei (4,10)
26. Grunt 1 zu HEALTH2 (1,12)
27. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (1,7)
28. Grunt 1 zu HEALTH2 (1,7)
29. Grunt 2 (GOOBER) auf Grunt-Pfütze (4,10)
30. Grunt 2 (GOOBER) auf Grunt-Pfütze (5,6)
31. Grunt 1 zu Schalter SWITCH_ONE (5,15)
32. Grunt 1 greift Gegner 11 an (SmartChaser, GOOBER) bei (3,15)
33. Grunt 2 (GOOBER) auf Grunt-Pfütze (3,15)
34. Grunt 2 (GOOBER) auf Grunt-Pfütze (1,18)
35. Grunt 2 zu Schalter SWITCH_MANY (1,20)
36. neuen Grunt auf den Erschaffungspunkt (1,15)
37. Grunt 16 zu Schalter SWITCH_MANY (1,24)
38. Grunt 1 zu SUPERSPEED (4,22)
39. Grunt 1 zu Schalter SWITCH_ONE (21,22)
40. Grunt 1 zu BEACHBALL (18,24)
41. Grunt 1 gibt Spielzeug BEACHBALL (23,26)
42. Grunt 1 zu Schalter SWITCH_YSTEP (20,31)
43. Grunt 1 zu Schalter SWITCH_GSTEP (1,29)
44. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (2,32)
45. Grunt 2 zu HEALTH2 (4,33)
46. Grunt 16 zu HEALTH2 (3,36)
47. Grunt 1 greift Gegner 9 an (SmartChaser, GOOBER) bei (10,35)
48. Grunt 1 zu MEGAPHONEZ (12,34)
49. Grunt 1 bekommt aus der Maschine JACKINTHEBOX
50. Grunt 16 zu WARPSTONEZ3 (28,34)
51. Grunt 16 zu Fort (34,34)

## Level 8

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/2Gr4.html). Karte 38x38, 3 eigene Gruntz, 7 Gegner, Fort (7,33), Warpstein (8,27), Kontrollpunkte verlangen BEACHBALL, GAUNTLETZ, GOOBER, JACKINTHEBOX, 2 selbstschaltende Kacheln.

Der rote Schalterweg des zweiten Grunts (Schritt 24) stammt aus dem Wegsucher, der Rest ist nach der Lösung von Hand gebaut. Zwei Stellen gingen erst nach Fehlerbehebungen an der Engine (Halteschalter unter der toten Wache, Dauer am blauen Trittschalter, siehe durchspielen.md). Gegen das Feuer der Gunhat-Gegner weicht die Route aus. Münzen und Geheimnisse sind ausgelassen.

1. Grunt 1 zu Schalter SWITCH_TIME (11,12)
2. Grunt 1 zu MEGAPHONEZ (17,14)
3. Grunt 1 zu Schalter SWITCH_TIME (17,12)
4. Grunt 1 bekommt aus der Maschine GOOBER
5. Grunt 1 (GOOBER) auf Grunt-Pfütze (12,9)
6. Grunt 1 (GOOBER) auf Grunt-Pfütze (3,8)
7. Grunt 1 (GOOBER) auf Grunt-Pfütze (2,17)
8. Grunt 7 zu GAUNTLETZ (14,5)
9. Grunt 7 greift Gegner 2 an (Defender, GUNHAT) bei (10,2)
10. Grunt 1 (GOOBER) auf Grunt-Pfütze (10,2)
11. Grunt 7 zu HEALTH2 (1,12)
12. Grunt 7 zu Schalter SWITCH_MANY (8,9)
13. Grunt 1 zu Schalter SWITCH_MANY (6,11)
14. neuen Grunt auf den Erschaffungspunkt (8,2)
15. Grunt 11 zu ROCK (18,2)
16. Grunt 1 zu Schalter SWITCH_CHECK (16,7)
17. Grunt 11 (ROCK) auf Gegner 10 (Defender) (3-mal)
18. Grunt 11 (ROCK) auf Gegner 6 (DumbChaser) (5-mal)
19. Grunt 7 zu Schalter SWITCH_CHECK (16,6)
20. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (20,7)
21. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (21,7)
22. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (22,7)
23. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (23,7), ohne zu warten
24. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (25,6)
25. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (26,6)
26. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (32,6)
27. Grunt 1 (GOOBER) auf Grunt-Pfütze (34,6)
28. Grunt 11 zu Schalter SWITCH_GSTEP (31,1)
29. Grunt 11 zu Schalter SWITCH_GSTEP (30,1)
30. Grunt 1 (GOOBER) auf Grunt-Pfütze (36,6)
31. Grunt 11 zu Schalter SWITCH_GSTEP (31,1)
32. Grunt 7 greift Gegner 4 an (Defender, GOOBER) bei (35,11)
33. Grunt 1 (GOOBER) auf Grunt-Pfütze (35,11)
34. Grunt 7 (GAUNTLETZ) auf Riesenfels (31,12)
35. Grunt 7 zu Schalter SWITCH_BSTEP (31,16)
36. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (29,8)
37. Grunt 7 zu BEACHBALL (29,8)
38. Grunt 7 zu Schalter SWITCH_RHOLD (30,12) (2-mal)
39. Grunt 11 zu Schalter SWITCH_ONE (35,2)
40. Grunt 1 zu JACKINTHEBOX (36,21)
41. Grunt 1 zu Schalter SWITCH_CHECK (34,26)
42. Grunt 7 zu Schalter SWITCH_CHECK (35,26)
43. Grunt 7 gibt Spielzeug BEACHBALL an Gegner 5 (DumbChaser) bei (33,31)
44. Grunt 1 gibt Spielzeug JACKINTHEBOX an Gegner 8 (DumbChaser) bei (28,32)
45. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (27,25)
46. Grunt 7 zu HEALTH2 (22,23)
47. Grunt 7 zu HEALTH2 (21,16)
48. Grunt 7 greift Gegner 3 an (DumbChaser, GUNHAT) bei (26,19)
49. Grunt 1 (GOOBER) auf Grunt-Pfütze (26,19)
50. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (26,25)
51. neuen Grunt auf den Erschaffungspunkt (8,2)
52. Grunt 1 zu Schalter SWITCH_RHOLD (14,24)
53. Grunt 7 zu Schalter SWITCH_RSTEP (24,17)
54. Grunt 11 zu Schalter SWITCH_GSTEP (31,1)
55. Grunt 1 zu Schalter SWITCH_RSTEP (20,28)
56. Grunt 1 zu Schalter SWITCH_RSTEP (22,33)
57. Grunt 1 zu Schalter SWITCH_GSTEP (23,33)
58. Grunt 1 zu Schalter SWITCH_RSTEP (13,36)
59. Grunt 1 zu HEALTH2 (14,35)
60. Grunt 1 zu SPY (15,32)
61. Grunt 1 zu Schalter SWITCH_MANY (12,34)
62. Grunt 1 zu Schalter SWITCH_RSTEP (13,36)
63. Grunt 7 zu Schalter SWITCH_RSTEP (14,29)
64. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (13,27)
65. Grunt 7 zu Schalter SWITCH_ONE (11,27)
66. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (10,27)
67. Grunt 1 zu Schalter SWITCH_MANY (12,34)
68. Grunt 7 zu WARPSTONEZ4 (8,27)
69. Grunt 7 zu Schalter SWITCH_MANY (4,27)
70. Grunt 9 (GAUNTLETZ) auf Fels oder Ziegel (7,31) (2-mal)
71. Grunt 7 zu Fort (7,33) (2-mal)

## Level 9

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/3TT1.html). Karte 46x46, 2 eigene Gruntz, 10 Gegner, Fort (3,5), Warpstein (7,33), Kontrollpunkte verlangen BIGWHEEL, GAUNTLETZ, GOOBER, JACKINTHEBOX, 6 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard.

Das Pyramidenfeld schaltet zuerst die Rollkugel im Takt, später ein zweiter Grunt an den beiden Trittschaltern; die Schritte darin sind mit reach und von Hand ausgezählt. Münzen und Geheimnisse sind ausgelassen.

1. Grunt 1 zu MEGAPHONEZ (26,19)
2. Grunt 1 bekommt aus der Maschine GAUNTLETZ
3. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (36,14)
4. Grunt 1 greift Gegner 8 an (Defender) bei (37,16)
5. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (36,13)
6. Grunt 1 zu MEGAPHONEZ (36,12)
7. Grunt 2 bekommt aus der Maschine GOOBER
8. Grunt 2 (GOOBER) auf Grunt-Pfütze (37,16)
9. Grunt 2 (GOOBER) auf Grunt-Pfütze (36,21)
10. Grunt 2 zu Schalter SWITCH_BHOLD (40,14)
11. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (38,2)
12. Grunt 1 zu Schalter SWITCH_ONE (33,2)
13. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (41,34)
14. Grunt 1 zu MEGAPHONEZ (42,34)
15. Grunt 1 zu Schalter SWITCH_ONE (28,23)
16. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (24,20)
17. Grunt 1 zu Schalter SWITCH_YHOLD (24,19)
18. Grunt 1 zu Schalter SWITCH_GSTEP (25,22)
19. Grunt 1 zu Schalter SWITCH_RSTEP (25,24)
20. Grunt 1 zu Schalter SWITCH_CHECK (25,30)
21. Grunt 2 (GOOBER) auf Grunt-Pfütze (25,23)
22. Grunt 2 (GOOBER) auf Grunt-Pfütze (24,18)
23. Grunt 2 zu Schalter SWITCH_CHECK (26,30)
24. neuen Grunt auf den Erschaffungspunkt (44,34)
25. Grunt 13 bekommt aus der Maschine JACKINTHEBOX
26. Grunt 1 zu Schalter SWITCH_GSTEP (25,22)
27. Grunt 1 zu Schalter SWITCH_RSTEP (25,24)
28. Grunt 1 zu Schalter SWITCH_GSTEP (25,22) (2-mal)
29. Grunt 1 zu Schalter SWITCH_RSTEP (25,24)
30. Grunt 13 zu Schalter SWITCH_CHECK (27,30)
31. Grunt 1 zu Schalter SWITCH_CHECK (25,30)
32. Grunt 1 greift Gegner 3 an (DumbChaser, SHIELD) bei (25,31)
33. Grunt 13 gibt Spielzeug JACKINTHEBOX an Gegner 9 (Defender) bei (40,37)
34. Grunt 13 zu Schalter SWITCH_BSTEP (35,43)
35. Grunt 13 zu SHOVEL (35,41)
36. Grunt 13 (SHOVEL) auf Loch (23,36)
37. Grunt 13 zu Schalter SWITCH_YHOLD (22,36)
38. Grunt 2 (GOOBER) auf Grunt-Pfütze (25,31)
39. Grunt 2 (GOOBER) auf Grunt-Pfütze (31,34)
40. Grunt 2 (GOOBER) auf Grunt-Pfütze (22,42)
41. Grunt 1 zu Grunt-Pfütze (17,39)
42. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (15,40)
43. Grunt 2 (GOOBER) auf Grunt-Pfütze (17,39)
44. Grunt 2 zu TOOB (16,43)
45. neuen Grunt auf den Erschaffungspunkt (1,44)
46. Grunt 2 zu Schalter SWITCH_GHOLD (4,41)
47. Grunt 2 zu Schalter SWITCH_BSTEP (4,43)
48. Grunt 2 zu Schalter SWITCH_ONE (2,41)
49. Grunt 2 zu WARPSTONEZ1 (7,33)
50. Grunt 2 zu Schalter SWITCH_BSTEP (9,33)
51. Grunt 1 zu HEALTH2 (14,37)
52. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (15,31)
53. Grunt 1 greift Gegner 5 an (Defender, SHIELD) bei (15,31)
54. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (14,31)
55. Grunt 1 zu Grunt-Pfütze (15,31)
56. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (19,28)
57. Grunt 14 zu BIGWHEEL (19,28)
58. Grunt 14 zu Schalter SWITCH_CHECK (16,26)
59. Grunt 1 zu Schalter SWITCH_CHECK (15,26)
60. Grunt 14 gibt Spielzeug BIGWHEEL an Gegner 7 (PostGuard) bei (8,27)
61. Grunt 1 zu HEALTH2 (6,16)
62. Grunt 1 zu REACTIVEARMOR (8,14)
63. Grunt 1 greift Gegner 4 an (SmartChaser, SWORD) bei (11,8)
64. Grunt 1 greift Gegner 6 an (SmartChaser, SWORD) bei (10,11)
65. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (3,3) (3-mal)
66. Grunt 2 zu Fort (3,5)

## Level 10

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/3TT2.html). Karte 46x46, 2 eigene Gruntz, 14 Gegner, Fort (39,42), Warpstein (31,22), Kontrollpunkte verlangen BOMB, GAUNTLETZ, GOOBER, SHOVEL, Gefahren und Technik: ObjectDropper, RollingBall, StaticHazard, Teleporter.

Abweichungen: Der Vulkan muss gebrochen werden (die Lösung führt ihn als optional, ohne ihn kommt der erste Grunt aber nicht weiter). Den zweiten Boxhandschuh-Verteidiger umgeht die Route, statt ihn zu töten. Münzen und Geheimnisse sind ausgelassen.

1. Grunt 1 zu BIGWHEEL (5,7)
2. Grunt 1 gibt Spielzeug BIGWHEEL an Gegner 10 (Defender) bei (10,4)
3. Grunt 1 zu MEGAPHONEZ (19,9)
4. Grunt 1 bekommt aus der Maschine GAUNTLETZ
5. Grunt 1 (GAUNTLETZ) auf Riesenfels (21,5)
6. Grunt 1 greift Gegner 5 an (Defender, SHIELD) bei (24,5)
7. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (31,3)
8. Grunt 1 zu Schalter SWITCH_RSTEP (31,3)
9. Grunt 1 zu HEALTH2 (33,2)
10. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,10)
11. Grunt 1 zu Schalter SWITCH_GHOLD (29,11)
12. Grunt 2 zu GOOBER (35,10)
13. Grunt 2 (GOOBER) auf Grunt-Pfütze (41,5)
14. Grunt 2 (GOOBER) auf Grunt-Pfütze (40,3)
15. Grunt 2 (GOOBER) auf Grunt-Pfütze (42,17)
16. Grunt 2 (GOOBER) auf Grunt-Pfütze (23,5)
17. neuen Grunt auf den Erschaffungspunkt (33,17)
18. Grunt 2 zu Schalter SWITCH_GHOLD (36,19)
19. Grunt 17 zu Schalter SWITCH_ONE (30,15)
20. Grunt 17 zu MEGAPHONEZ (24,16)
21. Grunt 17 bekommt aus der Maschine SHOVEL
22. Grunt 17 (SHOVEL) auf Loch (28,12)
23. Grunt 17 (SHOVEL) auf Loch (22,16)
24. Grunt 17 zu Schalter SWITCH_CHECK (16,15)
25. Grunt 2 zu Schalter SWITCH_CHECK (16,14)
26. Grunt 1 zu Schalter SWITCH_GHOLD_LO (29,11)
27. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (28,11)
28. Grunt 1 zu Schalter SWITCH_CHECK (16,16)
29. Grunt 1 zu DEATHTOUCH (6,13)
30. Grunt 1 greift Gegner 8 an (Defender, SHIELD) bei (3,18)
31. Grunt 1 greift Gegner 3 an (Defender, SHIELD) bei (3,22)
32. Grunt 1 greift Gegner 9 an (Defender, SHIELD) bei (5,26)
33. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (11,24)
34. Grunt 2 zu TOOB (11,24)
35. Grunt 1 zu HEALTH2 (10,24)
36. Grunt 2 zu Schalter SWITCH_ONE (4,33)
37. Grunt 2 zu Schalter SWITCH_BHOLD (2,34)
38. Grunt 17 zu Schalter SWITCH_YHOLD (21,26)
39. Grunt 17 (SHOVEL) auf Loch (22,26)
40. Grunt 17 zu Schalter SWITCH_YHOLD (23,26)
41. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (27,25), ohne zu warten
42. Grunt 1 zu Schalter SWITCH_GSTEP (27,26)
43. Grunt 1 greift Gegner 11 an (DumbChaser, GOOBER) bei (29,27)
44. Grunt 17 zu BOMB (18,33)
45. Grunt 17 zu Schalter SWITCH_CHECK (13,39)
46. Grunt 1 zu Schalter SWITCH_CHECK (13,37)
47. Grunt 17 (BOMB) auf  (5,41), ohne zu warten
48. Grunt 1 zu Schalter SWITCH_GHOLD (6,41)
49. Grunt 1 zu HEALTH1 (27,37)
50. Grunt 1 zu HEALTH1 (31,33)
51. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (32,22)
52. Grunt 1 greift Gegner 7 an (DumbChaser, GOOBER) bei (33,24)
53. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (32,23), ohne zu warten
54. Grunt 2 zu Grunt-Pfütze (21,42)
55. Grunt 2 zu Schalter SWITCH_BSTEP (43,36)
56. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (39,40)
57. Grunt 1 zu BOMB (33,42)
58. Grunt 1 (BOMB) auf  (39,39), ohne zu warten
59. Grunt 2 zu WARPSTONEZ2 (31,22)
60. Grunt 2 zu Fort (39,42)

## Level 11

Gefahren, zum Teil aus Komplettlösung (https://gooroosgruntz.info/3TT3.html). Karte 46x46, 2 eigene Gruntz, 15 Gegner, Fort (40,42), Warpstein (13,40), Kontrollpunkte verlangen CLUB, GAUNTLETZ, SHIELD, 2 selbstschaltende Kacheln, Gefahren und Technik: ObjectDropper, RollingBall, StaticHazard.

1. Grunt 2 zu MEGAPHONEZ (29,31)
2. Grunt 1 bekommt aus der Maschine GAUNTLETZ
3. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (28,25)
4. Grunt 2 zu Schalter SWITCH_RHOLD (34,14) (2-mal)
5. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (28,2)
6. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (39,6)
7. Grunt 1 zu Schalter SWITCH_GSTEP (39,6)
8. Grunt 1 zu MEGAPHONEZ (42,3)
9. Grunt 2 bekommt aus der Maschine CLUB
10. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (36,14)
11. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (43,20)
12. Grunt 1 zu Schalter SWITCH_GSTEP (43,20)
13. Grunt 2 zu Schalter SWITCH_RHOLD (34,14)
14. Grunt 1 zu HEALTH2 (36,17)
15. Grunt 1 greift Gegner 14 an (DumbChaser) bei (37,18)
16. Grunt 1 zu HEALTH2 (43,24)
17. Grunt 1 zu Schalter SWITCH_CHECK (37,30)
18. Grunt 1 zu Schalter SWITCH_ONE (37,28)
19. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (37,19)
20. Grunt 2 zu Schalter SWITCH_CHECK (37,30)
21. Grunt 1 zu Schalter SWITCH_CHECK (37,29)
22. Grunt 1 zu HEALTH2 (19,24)
23. Grunt 2 zu HEALTH1 (13,27)
24. Grunt 1 greift Gegner 17 an (DumbChaser) bei (18,24)
25. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (17,28)
26. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (14,18)
27. Grunt 1 zu Schalter SWITCH_ONE (14,14)
28. Grunt 1 zu Schalter SWITCH_ONE (9,14)
29. Grunt 2 zu Schalter SWITCH_CHECK (4,12)
30. Grunt 1 zu Schalter SWITCH_CHECK (3,12)
31. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,41)
32. Grunt 2 greift Gegner 8 an (DumbChaser) bei (20,41)
33. Grunt 2 greift Gegner 10 an (DumbChaser) bei (18,42)
34. Grunt 2 zu HEALTH2 (23,40)
35. Grunt 2 zu HEALTH2 (23,44)
36. Grunt 1 zu Schalter SWITCH_CHECK_LO (4,12)
37. Grunt 1 zu Schalter SWITCH_CHECK_LO (3,12)
38. Grunt 1 zu HEALTH2 (2,31)
39. Grunt 2 zu WARPSTONEZ3 (13,40)
40. Grunt 1 zu HEALTH2 (7,31)
41. Grunt 1 (GAUNTLETZ) auf Fels oder Ziegel (29,42) (4-mal)
42. Grunt 1 greift Gegner 7 an (Brick, BRICK) bei (30,42)
43. Grunt 1 zu Schalter SWITCH_TIME (43,37)
44. Grunt 1 zu Schalter SWITCH_RHOLD (37,37)
45. Grunt 2 zu Fort (39,42)

## Level 12

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/3TT4.html). Karte 46x46, 4 eigene Gruntz, 14 Gegner, Fort (30,43), Warpstein (39,18), Kontrollpunkte verlangen GAUNTLETZ, GLOVEZ, GOOBER, SPY, 15 selbstschaltende Kacheln, Gefahren und Technik: ObjectDropper, RollingBall, Teleporter.

Die Zeitpyramiden gehen in zwei Etappen: in der Nische (35,24) warten, bis der Silberschalter wieder auslöst. Das Go-Kart schickt den letzten Verfolger auf eine Zufallsfahrt, bei uns nicht in die Lava, der Weg zur Festung geht an ihm vorbei. Beim Absetzen des neuen Grunts zählt der Zeitpunkt, über den Erschaffungspunkt fliegt der Abwerfer.

1. Grunt 2 zu Schalter SWITCH_MANY (1,31)
2. Grunt 3 zu Schalter SWITCH_MANY (1,36)
3. Grunt 1 zu Schalter SWITCH_ONE (13,42)
4. Grunt 1 zu GLOVEZ (18,42)
5. Grunt 1 (GLOVEZ) auf  (22,42)
6. Grunt 1 (GLOVEZ) auf  (24,39)
7. Grunt 1 zu HEALTH2 (16,39)
8. Grunt 1 (GLOVEZ) auf  (21,38), ohne zu warten
9. Grunt 2 zu MEGAPHONEZ (17,32)
10. Grunt 2 zu Schalter SWITCH_ONE (16,33)
11. Grunt 1 zu HEALTH1 (34,36)
12. Grunt 1 zu Schalter SWITCH_ONE (30,30)
13. Grunt 3 bekommt aus der Maschine GAUNTLETZ
14. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (0,45)
15. Grunt 3 zu Schalter SWITCH_BSTEP (0,45)
16. Grunt 3 zu Schalter SWITCH_TIME (33,29)
17. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (33,20)
18. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (28,23)
19. Grunt 3 zu Schalter SWITCH_GSTEP (28,24)
20. Grunt 2 zu Schalter SWITCH_ONE_LO (30,30)
21. Grunt 2 zu MEGAPHONEZ (32,12)
22. Grunt 2 bekommt aus der Maschine BOMB
23. Grunt 2 (BOMB) auf  (28,18), ohne zu warten
24. Grunt 3 zu GAUNTLETZ (26,18)
25. Grunt 3 zu Schalter SWITCH_CHECK (24,17)
26. Grunt 1 zu Schalter SWITCH_CHECK (24,19)
27. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (15,17)
28. Grunt 3 zu MEGAPHONEZ (14,16)
29. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (17,17)
30. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (17,16), ohne zu warten
31. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (19,16)
32. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (16,19)
33. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (14,20)
34. Grunt 3 (GAUNTLETZ) auf Fels oder Ziegel (18,23), ohne zu warten
35. Grunt 3 greift Gegner 8 an (PostGuard, GOOBER) bei (18,21)
36. Grunt 3 zu GOOBER (20,20)
37. Grunt 3 (GOOBER) auf Grunt-Pfütze (18,21)
38. Grunt 1 bekommt aus der Maschine SPY
39. Grunt 1 zu HEALTH2 (4,24)
40. Grunt 3 greift Gegner 5 an (HitAndRun, GOOBER) bei (3,23)
41. Grunt 3 (GOOBER) auf Grunt-Pfütze (5,16)
42. Grunt 3 (GOOBER) auf Grunt-Pfütze (3,22)
43. Grunt 1 zu Schalter SWITCH_BSTEP (1,18)
44. Grunt 3 zu Schalter SWITCH_CHECK (6,8)
45. Grunt 1 zu Schalter SWITCH_CHECK (6,10)
46. Grunt 1 zu HEALTH2 (20,1)
47. Grunt 3 (GOOBER) auf Gegner 17 (ToolThief)
48. Grunt 1 greift Gegner 17 an (ToolThief, GOOBER) bei (29,4)
49. Grunt 3 zu GOOBER (29,4)
50. Grunt 3 (GOOBER) auf Grunt-Pfütze (29,4)
51. Grunt 1 zu Schalter SWITCH_GHOLD (32,1)
52. Grunt 3 zu Schalter SWITCH_GSTEP (34,9)
53. neuen Grunt auf den Erschaffungspunkt (36,11)
54. Grunt 1 zu Schalter SWITCH_ONE (38,9)
55. Grunt 19 zu Schalter SWITCH_ONE_LO (38,9)
56. Grunt 19 zu GAUNTLETZ (43,14)
57. Grunt 19 zu Schalter SWITCH_ONE_LO (38,9)
58. Grunt 19 (GAUNTLETZ) auf Riesenfels (40,5)
59. Grunt 19 zu Schalter SWITCH_ONE_LO (38,9)
60. Grunt 3 zu Schalter SWITCH_ONE_LO (38,9)
61. Grunt 3 zu HEALTH3 (40,4)
62. Grunt 3 zu Schalter SWITCH_ONE_LO (38,9)
63. Grunt 19 (GAUNTLETZ) auf Fels oder Ziegel (42,16)
64. Grunt 19 (GAUNTLETZ) auf Gegner 6 (Defender)
65. Grunt 3 greift Gegner 6 an (Defender, GOOBER) bei (42,16)
66. Grunt 19 zu Grunt-Pfütze (42,16)
67. Grunt 19 (GAUNTLETZ) auf Fels oder Ziegel (39,18)
68. Grunt 3 zu Grunt-Pfütze (42,16)
69. Grunt 19 (GAUNTLETZ) auf Fels oder Ziegel (40,23)
70. Grunt 19 (GAUNTLETZ) auf Gegner 7 (Defender)
71. Grunt 3 greift Gegner 7 an (Defender, GOOBER) bei (40,23)
72. Grunt 19 zu Grunt-Pfütze (40,23)
73. Grunt 19 (GAUNTLETZ) auf Fels oder Ziegel (41,29), ohne zu warten
74. Grunt 3 zu Grunt-Pfütze (40,23)
75. Grunt 3 zu GOKART (44,31)
76. Grunt 3 gibt Spielzeug GOKART an Gegner 11 (DumbChaser) bei (41,37)
77. Grunt 1 zu Grunt-Pfütze (42,16)
78. Grunt 1 zu WARPSTONEZ4 (39,18)
79. Grunt 1 zu Grunt-Pfütze (40,23)
80. Grunt 1 zu Fort (30,43)

## Level 13

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/4HS1.html). Karte 48x48, 2 eigene Gruntz, 19 Gegner, Fort (23,10), Warpstein (29,3), Kontrollpunkte verlangen CLUB, GOOBER, SHOVEL, 7 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard.

Die Flügel haben 10 s Flugzeit über Gefahren, der Weg über (14,38) reicht. Die zwei gelben Halteschalter müssen umgetreten werden, während der Grunt durch die Pfeile fährt. Der Toob-Wächter wird nicht bekehrt (bei uns reicht das Leben dafür nicht) und auch nicht gebraucht.

1. Grunt 11 zu MEGAPHONEZ (16,2)
2. Grunt 11 bekommt aus der Maschine GAUNTLETZ
3. Grunt 11 (GAUNTLETZ) auf Fels oder Ziegel (12,6)
4. Grunt 11 zu Schalter SWITCH_YHOLD (10,6)
5. Grunt 11 zu Schalter SWITCH_YHOLD (10,18)
6. Grunt 11 zu Schalter SWITCH_RHOLD (17,21)
7. Grunt 11 (GAUNTLETZ) auf Fels oder Ziegel (26,17)
8. Grunt 11 zu MEGAPHONEZ (26,16)
9. Grunt 10 bekommt aus der Maschine GOOBER
10. Grunt 11 (GAUNTLETZ) auf Fels oder Ziegel (20,29)
11. Grunt 11 zu SHOVEL (20,29)
12. Grunt 11 zu Schalter SWITCH_CHECK (22,27)
13. Grunt 10 zu Schalter SWITCH_CHECK (24,27)
14. Grunt 10 zu Schalter SWITCH_GHOLD (19,32)
15. Grunt 11 greift Gegner 1 an (HitAndRun, NERFGUN) bei (8,30)
16. Grunt 11 greift Gegner 15 an (HitAndRun, NERFGUN) bei (6,23)
17. Grunt 11 (SHOVEL) auf Erdhügel (4,24)
18. Grunt 11 zu Erdhügel (4,24)
19. Grunt 11 greift Gegner 6 an (HitAndRun, NERFGUN) bei (4,20)
20. Grunt 11 greift Gegner 16 an (HitAndRun, NERFGUN) bei (8,25)
21. Grunt 11 zu Schalter SWITCH_GHOLD (10,34)
22. Grunt 10 (GOOBER) auf Grunt-Pfütze (12,34)
23. Grunt 10 (GOOBER) auf Grunt-Pfütze (12,32)
24. Grunt 10 (GOOBER) auf Grunt-Pfütze (1,28)
25. Grunt 10 (GOOBER) auf Grunt-Pfütze (6,19)
26. neuen Grunt auf den Erschaffungspunkt (5,17)
27. Grunt 11 (SHOVEL) auf Loch (1,35)
28. Grunt 11 (SHOVEL) auf Loch (2,35)
29. Grunt 11 (SHOVEL) auf Loch (3,35)
30. Grunt 11 (SHOVEL) auf Loch (4,35)
31. Grunt 10 zu Erdhügel (4,24)
32. Grunt 10 zu Erdhügel (2,35)
33. Grunt 10 zu Erdhügel (3,38)
34. Grunt 10 zu Erdhügel (2,39)
35. Grunt 10 zu GAUNTLETZ (3,43)
36. Grunt 10 zu Erdhügel (2,39)
37. Grunt 10 zu Erdhügel (3,38)
38. Grunt 10 zu Erdhügel (1,35)
39. Grunt 10 zu Erdhügel (4,24)
40. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (5,18)
41. Grunt 22 zu Schalter SWITCH_GHOLD (10,34)
42. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (26,33), ohne zu warten
43. Grunt 10 zu Schalter SWITCH_BSTEP (26,33)
44. Grunt 10 zu Erdhügel (23,30)
45. Grunt 10 zu Erdhügel (4,35)
46. Grunt 10 zu Erdhügel (3,38)
47. Grunt 10 zu Erdhügel (2,39)
48. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (4,41) (4-mal)
49. Grunt 10 greift Gegner 12 an (Brick, BRICK) bei (5,41)
50. Grunt 10 zu Grunt-Pfütze (5,41)
51. Grunt 10 zu Schalter SWITCH_MANY (6,43)
52. Grunt 11 zu Erdhügel (2,35)
53. Grunt 11 zu Schalter SWITCH_YHOLD (4,36)
54. Grunt 11 zu Erdhügel (2,38)
55. Grunt 11 zu Erdhügel (2,39)
56. Grunt 11 zu Grunt-Pfütze (5,41)
57. Grunt 11 zu Schalter SWITCH_MANY (6,39)
58. Grunt 22 zu Erdhügel (4,35)
59. Grunt 22 zu Erdhügel (3,38)
60. Grunt 22 zu Erdhügel (2,39)
61. Grunt 22 zu Grunt-Pfütze (5,41)
62. Grunt 22 zu WINGZ (6,36)
63. Grunt 22 zu Schalter SWITCH_BHOLD (21,37)
64. Grunt 22 (WINGZ) auf Gegner 13 (Defender)
65. Grunt 22 (WINGZ) auf Gegner 14 (Defender)
66. Grunt 22 zu Schalter SWITCH_BHOLD (21,37)
67. Grunt 11 (SHOVEL) auf Loch (12,42)
68. Grunt 10 zu Erdhügel (12,42)
69. Grunt 11 zu Erdhügel (12,42)
70. Grunt 22 zu Schalter SWITCH_BSTEP (30,38)
71. Grunt 22 greift Gegner 9 an (DumbChaser, NERFGUN) bei (30,41)
72. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (34,45)
73. Grunt 11 zu HEALTH1 (34,45)
74. Grunt 10 zu Schalter SWITCH_ONE (36,45)
75. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (45,45)
76. Grunt 10 zu Schalter SWITCH_YHOLD (46,46)
77. Grunt 10 zu Schalter SWITCH_YHOLD_LO (46,46)
78. Grunt 22 zu CLUB (43,41)
79. Grunt 22 greift Gegner 2 an (Defender, GOOBER) bei (44,38)
80. Grunt 22 zu Schalter SWITCH_CHECK (43,36)
81. Grunt 11 zu Schalter SWITCH_CHECK (44,36)
82. Grunt 22 zu HEALTH2 (43,21)
83. Grunt 22 zu HEALTH2 (37,29)
84. Grunt 22 greift Gegner 21 an (DumbChaser, GLOVEZ) bei (36,28)
85. Grunt 11 zu Schalter SWITCH_BSTEP (34,29)
86. Grunt 22 zu Grunt-Pfütze (38,30)
87. Grunt 22 zu CONVERSION (45,9)
88. Grunt 22 (CLUB) auf Gegner 7 (DumbChaser)
89. Grunt 22 (CLUB) auf Gegner 19 (DumbChaser)
90. Grunt 18 zu Schalter SWITCH_GSTEP (42,1)
91. Grunt 7 zu Schalter SWITCH_ONE (37,12)
92. Grunt 7 greift Gegner 20 an (Defender, GLOVEZ) bei (32,10)
93. Grunt 7 greift Gegner 5 an (Defender, GLOVEZ) bei (34,11)
94. Grunt 19 zu Grunt-Pfütze (35,10)
95. Grunt 19 zu Schalter SWITCH_MANY (29,15)
96. Grunt 18 zu Grunt-Pfütze (35,11)
97. Grunt 18 zu Schalter SWITCH_MANY (30,15)
98. Grunt 7 zu Grunt-Pfütze (35,10)
99. Grunt 7 (GAUNTLETZ) auf Fels oder Ziegel (24,8)
100. Grunt 11 zu Grunt-Pfütze (35,10)
101. Grunt 11 zu WARPSTONEZ1 (29,3)
102. Grunt 11 zu Fort (23,10)

## Level 14

Gefahren, aus Komplettlösung (https://gooroosgruntz.info/4HS2.html). Karte 48x48, 3 eigene Gruntz, 10 Gegner, Fort (26,5), Warpstein (30,1), Kontrollpunkte verlangen GAUNTLETZ, SPY, Gefahren und Technik: RollingBall, StaticHazard, Teleporter.

Die Zeitpyramiden (Schritte 16 und 17) dienen nur dem Buchstaben und entfallen, die Schaufel (20, 21) nur dem Geheimnis. Der Weg vom Osten zur Festung führt durch die zwei Riesenfelsen, die verdeckten Löcher daneben bleiben liegen. Den Ziegelstapel (28,6) bricht der Gauntletz-Grunt, nachdem er den Warpstein freigelegt hat.

1. Grunt 10 zu GAUNTLETZ (16,22)
2. Grunt 10 greift Gegner 3 an (SmartChaser) bei (24,16)
3. Grunt 2 zu BOMB (24,25)
4. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (23,12) (2-mal)
5. Grunt 2 (BOMB) auf Fels oder Ziegel (23,12), ohne zu warten
6. Grunt 1 zu GOOBER (26,16)
7. Grunt 1 (GOOBER) auf Grunt-Pfütze (24,16)
8. Grunt 1 (GOOBER) auf Gegner 4 (ToolThief)
9. Grunt 10 (GAUNTLETZ) auf Gegner 4 (ToolThief)
10. Grunt 1 greift Gegner 4 an (ToolThief, GOOBER) bei (19,10)
11. Grunt 1 zu GOOBER (19,10)
12. Grunt 1 (GOOBER) auf Grunt-Pfütze (19,10)
13. Grunt 1 (GOOBER) auf Grunt-Pfütze (20,16)
14. Grunt 10 zu HEALTH1 (12,2)
15. Grunt 1 zu HEALTH1 (13,2)
16. Grunt 1 (GOOBER) auf Grunt-Pfütze (7,3)
17. neuen Grunt auf den Erschaffungspunkt (1,6)
18. Grunt 10 zu Schalter SWITCH_MANY (4,2)
19. Grunt 1 zu Schalter SWITCH_MANY (2,4)
20. Grunt 14 zu Schalter SWITCH_RHOLD (1,8)
21. Grunt 10 zu MEGAPHONEZ (11,13)
22. Grunt 14 bekommt aus der Maschine BOMB
23. Grunt 14 (BOMB) auf Fels oder Ziegel (2,14), ohne zu warten
24. Grunt 1 zu MEGAPHONEZ (3,18)
25. Grunt 1 bekommt aus der Maschine SPY
26. Grunt 1 zu Schalter SWITCH_YSTEP (3,17) (7-mal)
27. Grunt 1 zu Schalter SWITCH_ONE (7,21)
28. Grunt 1 zu JUMPROPE (9,20)
29. Grunt 1 zu Schalter SWITCH_ONE_LO (7,21) (4-mal)
30. Grunt 1 zu Schalter SWITCH_ONE (3,23)
31. Grunt 1 zu Schalter SWITCH_ONE_LO (3,23) (3-mal)
32. Grunt 1 zu Schalter SWITCH_ONE (6,26)
33. Grunt 1 zu Schalter SWITCH_ONE_LO (6,26)
34. Grunt 10 zu Schalter SWITCH_ONE_LO (7,21)
35. Grunt 10 zu Schalter SWITCH_ONE_LO (3,23)
36. Grunt 10 zu Schalter SWITCH_ONE_LO (6,26) (2-mal)
37. Grunt 1 gibt Spielzeug JUMPROPE an Gegner 13 (ObjectGuard) bei (9,38)
38. Grunt 1 zu Schalter SWITCH_ONE (9,39)
39. Grunt 1 zu Schalter SWITCH_CHECK (14,38)
40. Grunt 10 zu Schalter SWITCH_CHECK (14,40)
41. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (17,40) (2-mal)
42. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (19,39)
43. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (20,40)
44. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (20,39)
45. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (21,40)
46. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (21,41)
47. Grunt 1 zu Schalter SWITCH_YHOLD (21,43)
48. Grunt 1 zu Schalter SWITCH_YHOLD (21,44)
49. Grunt 1 zu Schalter SWITCH_YHOLD (21,45)
50. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (21,38)
51. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (20,38)
52. Grunt 10 zu Schalter SWITCH_YHOLD (39,40)
53. Grunt 10 zu HEALTH2 (40,38)
54. Grunt 10 zu Schalter SWITCH_ONE (42,26)
55. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (40,21), ohne zu warten
56. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (43,3)
57. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (38,2)
58. Grunt 10 (GAUNTLETZ) auf Riesenfels (33,11)
59. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (33,13)
60. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (32,14)
61. Grunt 10 zu Erdhügel (33,14)
62. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (31,14)
63. Grunt 10 (GAUNTLETZ) auf Riesenfels (30,14)
64. Grunt 10 greift Gegner 8 an (SmartChaser) bei (28,10)
65. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (30,1)
66. Grunt 10 (GAUNTLETZ) auf Fels oder Ziegel (28,6) (2-mal)
67. Grunt 10 zu WARPSTONEZ2 (30,1)
68. Grunt 10 zu Fort (26,5)

## Level 15

Aus Daten gelesen: Karte 48x48, 2 eigene Gruntz, 15 Gegner, Fort (43,14), Warpstein (33,9), Kontrollpunkte verlangen BRICK, GAUNTLETZ, 10 selbstschaltende Kacheln, Gefahren und Technik: ObjectDropper, RollingBall, StaticHazard, Teleporter.

Gewonnen mit `19_level15.route`, nach https://gooroosgruntz.info/4HS3.html. Ab Schritt 17: Der Maurer setzt Ziegel in die drei Rollkugelbahnen ((35,11), (33,6), (30,9)), die Kugeln zerplatzen daran. Der Schwert-Verteidiger bekommt den Wasserball. Warpstein-Träger und Maurer tauschen den roten Halteschalter (46,8), dann geht der Träger durch die roten Pyramiden ins Fort. Münzen, Geheimnisse und der schwarze Schalter bleiben aus.

## Level 16

Aus Daten gelesen: Karte 48x48, 2 eigene Gruntz, 18 Gegner, Fort (24,41), Warpstein (18,36), Kontrollpunkte verlangen GAUNTLETZ, NERFGUN, SHOVEL, SPRING, 9 selbstschaltende Kacheln, Gefahren und Technik: ObjectDropper, RollingBall, StaticHazard, Teleporter.

Gewonnen mit `20_level16.route`, nach https://gooroosgruntz.info/4HS4.html. Abweichungen: Ohne das zweite Geheimnis läuft auch der Gauntletz-Grunt selbst durch die Zeitpyramiden und das grüne Wurmloch (27,30) zurück; am Ende dient der orange Schalter (25,31).

## Level 17

Aus Daten gelesen: Karte 48x48, 3 eigene Gruntz, 10 Gegner, Fort (30,13), Warpstein (30,17), Kontrollpunkte verlangen SHOVEL, SPRING, SWORD, Gefahren und Technik: RollingBall, SpotLight, StaticHazard, Teleporter.

Gewonnen mit `21_level17.route`, nach https://gooroosgruntz.info/5HR1.html. Im Pfeillabyrinth werden alle vier schwarzen Einmalschalter gebraucht, dazu der gelbe Schalter (6,42). Der Zeitbomber, der dem Warpstein-Grunt folgt, ertrinkt, weil der blaue Trittschalter (29,4) die Brücke unter ihm senkt. Der rote Schalter wird nicht gebraucht.

## Level 18

Aus Daten gelesen: Karte 48x48, 2 eigene Gruntz, 18 Gegner, Fort (43,44), Warpstein (33,41), Kontrollpunkte verlangen GLOVEZ, GOOBER, SPRING, WELDER, WINGZ, 4 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard.

Offen. Bis Schritt 7 gefahren; Schritt 8 (Unverwundbarkeit, Bombengruntz, zwei weitere Gunhats) ist nicht gelöst, die Flüge danach sind nicht gefahren. Komplettlösung: https://gooroosgruntz.info/5HR2.html

## Level 19

Aus Daten gelesen: Karte 48x48, 1 eigene Gruntz, 15 Gegner, Fort (44,44), Warpstein (36,43), Kontrollpunkte verlangen GAUNTLETZ, Gefahren und Technik: RollingBall, SpotLight, StaticHazard.

Gewonnen mit `23_level19.route`, nach https://gooroosgruntz.info/5HR3.html, direkt gestartet. Die Auferstehungs- und die Einfrierrolle liest der Befehl `read`. Münzen und Geheimnisse ausgelassen.

## Level 20

Offen. Aus Daten gelesen: Karte 32x32, 1 eigene Gruntz, 0 Gegner, Fort (3,28), Warpstein (12,27), Gefahren und Technik: RollingBall, SpotLight, StaticHazard, Teleporter.

Rollkugel-Rätsel: die 8-Kugel muss über Wechselpfeile gelenkt werden, ohne zu zerbrechen (Hilfebuch 7,8). Der Wegsucher kennt die Lage der Kugel nicht und gibt nach wenigen Zuständen auf.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/5HR4.html

## Level 21

Aus Daten gelesen: Karte 60x60, 3 eigene Gruntz, 15 Gegner, Fort (5,23), Warpstein (13,22), Kontrollpunkte verlangen BRICK, GAUNTLETZ, SHOVEL, WINGZ, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Gewonnen (`25_level21.route`), nach https://gooroosgruntz.info/6Ho1.html. Münzen und Geheimnisse ausgelassen. Was über die Lösung hinaus nötig war:

1. Die zwei Gauntletz-Verteidiger (33,20) und (36,22): Der Ziegelgrunt gibt dem zweiten sein Quietschtier, die beiden anderen erschlagen derweil den ersten. Alle drei überleben.
2. Die Cola (28,19), (28,17), (14,12), (9,7) und (3,12) mitnehmen.
3. Ein Loch unter einem Hügel mit Bombe (58,20) wieder zuschaufeln, dann die Bombe aufheben.
4. Das Megaphon (10,6) holen, bevor der Boxhandschuh-Gegner darüberläuft, sonst ist das Quietschtier weg.
5. Am Ende lebt nur der Gauntletz-Grunt. Ohne Ziegel läuft er im Takt an der Olive vor dem Fort vorbei.

## Level 22

Aus Daten gelesen: Karte 60x60, 2 eigene Gruntz, 16 Gegner, Fort (43,55), Warpstein (43,52), Kontrollpunkte verlangen CLUB, GAUNTLETZ, TOOB, 7 selbstschaltende Kacheln, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Offen. Nach https://gooroosgruntz.info/6Ho2.html bis Schritt 13 gefahren: Der Keulengrunt steht auf seinem Kontrollpunktschalter (10,20), der Gauntletz-Grunt auf dem roten Halteschalter (3,39). Den Schwert-Objektwächter aus Schritt 4 schlagen beide, wenn die Keule zuerst hingeht und den ersten Hieb nimmt, während der Wächter nachlädt. In Schritt 14 ist der Anlauf, den Bombengrunt zum Würfel (29,19) zu locken, einmal versucht und nicht gelöst: Er zündet, sobald der Keulengrunt in Sichtweite kommt, und läuft auf dessen Kachel (so auch die Spielhilfe "Bomberz"). Zwischenstand `.local/work3544/22.p`.

## Level 23

Offen. Aus Daten gelesen: Karte 60x60, 2 eigene Gruntz, 22 Gegner, Fort (54,55), Warpstein (43,49), Kontrollpunkte verlangen GAUNTLETZ, NERFGUN, SWORD, TIMEBOMB, TOOB, WINGZ, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Zeitbomben-Grunt im Nordosten, Toob-Grunt im Westen. Zeitbomben legen und weglaufen kann der Wegsucher nicht.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/6Ho3.html

## Level 24

Offen. Aus Daten gelesen: Karte 60x60, 1 eigene Gruntz, 18 Gegner, Fort (55,34), Warpstein (54,29), Kontrollpunkte verlangen CLUB, GOOBER, JACKINTHEBOX, NERFGUN, SHIELD, SHOVEL, TIMEBOMB, 28 selbstschaltende Kacheln, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Pfeillabyrinth und Küchenschleim am Start geschafft (bis zum Grunt mit Steinen, 55,51). Danach Takt mit 57 Gefahren; laut Hilfebuch 13,26 zwei gebackene Gruntz vor dem blauen Wurmloch.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/6Ho4.html

## Level 25

Offen. Aus Daten gelesen: Karte 70x70, 1 eigene Gruntz, 21 Gegner, Fort (64,5), Warpstein (61,2), Kontrollpunkte verlangen BIGWHEEL, NERFGUN, SHOVEL, SPRING, TIMEBOMB, WINGZ, 44 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Ein gebackener Grunt mit Dreirad (33,51).

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/7MM1.html

## Level 26

Offen. Aus Daten gelesen: Karte 70x70, 2 eigene Gruntz, 21 Gegner, Fort (6,61), Warpstein (46,53), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, SHOVEL, SPRING, SQUEAKTOY, 16 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Zeitbomben-Grunt (31,12), zweiter Grunt unbewaffnet.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/7MM2.html

## Level 27

Offen. Aus Daten gelesen: Karte 42x42, 2 eigene Gruntz, 3 Gegner, Fort (3,23), Warpstein (7,23), Kontrollpunkte verlangen SQUEAKTOY, SWORD, 14 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter.

Zeitpyramidenfeld mit beiden Gruntz geschafft und Rollkugel bis zum schwarzen Schalter (Anfang von Hand). Am Ende überlebt nur ein Grunt bis zum Kontrollpunkt (24,2)/(24,3), der Schwert und Quietschtier gleichzeitig verlangt.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/7MM3.html

## Level 28

Offen. Aus Daten gelesen: Karte 70x70, 2 eigene Gruntz, 25 Gegner, Fort (63,5), Warpstein (64,9), Kontrollpunkte verlangen BOOMERANG, GAUNTLETZ, SPRING, SPY, 8 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Zwei Gruntz getrennt gestartet, einer mit Gauntletz. 70 Rollkugeln und Gefahren, Zauberstab. Der Wegsucher findet kein Timing.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/7MM4.html

## Level 29

Offen. Aus Daten gelesen: Karte 80x80, 4 eigene Gruntz, 33 Gegner, Fort (72,39), Warpstein (75,48), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, GRAVITYBOOTZ, NERFGUN, SHOVEL, SWORD, 46 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter, UFO.

Start mit Schwammpistole: laut Hilfebuch 77,64 stößt man damit eigene Gruntz weiter (schießen, dann den zweiten Grunt in die Bahn schicken). Dieses Zusammenspiel kennt der Wegsucher nicht. In der Engine nicht geprüft.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/8GS1.html

## Level 30

Offen. Aus Daten gelesen: Karte 80x80, 3 eigene Gruntz, 39 Gegner, Fort (7,72), Warpstein (4,54), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, 66 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter, UFO.

Drei Gruntz im Nordosten, einer mit Gauntletz und Lauflernhilfe.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/8GS2.html

## Level 31

Offen. Aus Daten gelesen: Karte 80x80, 5 eigene Gruntz, 10 Gegner, Fort (15,56), Warpstein (3,75), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, NERFGUN, SHOVEL, WARPSTONE, 33 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter, UFO.

Bis zu fünf Gruntz verteilt, Schwerkraftstiefel und Gauntletz. Karte 80 mal 80.

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/8GS3.html

## Level 32

Offen. Aus Daten gelesen: Karte 80x80, 5 eigene Gruntz, 36 Gegner, Fort (72,8), Warpstein (72,5), Kontrollpunkte verlangen BEACHBALL, GAUNTLETZ, GOOBER, NERFGUN, SHIELD, SHOVEL, SQUEAKTOY, WARPSTONE, YOYO, 37 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter, UFO.

Start mit fünf Gruntz, nur wenige Zustände: Gefahren im Takt (89).

Komplettlösung, noch nicht nachgefahren: https://gooroosgruntz.info/8GS4.html
