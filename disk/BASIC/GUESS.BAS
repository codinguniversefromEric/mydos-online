10 REM GUESS.BAS - guess the number
20 RANDOMIZE
30 N = RND(100): T = 0
40 PRINT "I'm thinking of a number from 1 to 100."
50 INPUT "Your guess"; G
60 T = T + 1
70 IF G < N THEN PRINT "Higher!": GOTO 50
80 IF G > N THEN PRINT "Lower!": GOTO 50
90 PRINT "Correct! You needed "; T; " tries."
100 INPUT "Play again (Y/N)"; A$
110 IF UCASE$(A$) = "Y" THEN 30
