10 REM BOUNCE.BAS - a ball you can steer (arrow keys), Q to quit
20 CLS: X = 10: Y = 5: DX = 1: DY = 1
30 LOCATE 1, 1: COLOR 14: PRINT "Arrow keys change direction, Q quits"
40 K$ = INKEY$
50 IF K$ = "" THEN 110
60 K = ASC(K$)
70 IF K = 128 THEN DY = -1
80 IF K = 129 THEN DY = 1
90 IF K = 130 THEN DX = -1
95 IF K = 131 THEN DX = 1
100 IF UCASE$(K$) = "Q" THEN 200
110 LOCATE Y, X: PRINT " ";
120 X = X + DX: Y = Y + DY
130 IF X < 2 OR X > 70 THEN DX = -DX: X = X + DX * 2
140 IF Y < 3 OR Y > 20 THEN DY = -DY: Y = Y + DY * 2
150 LOCATE Y, X: COLOR 10: PRINT "O";
160 WAIT 60
170 GOTO 40
200 COLOR 7: CLS: PRINT "Bye!"
