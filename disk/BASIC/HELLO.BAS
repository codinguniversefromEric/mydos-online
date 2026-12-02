10 REM HELLO.BAS - your first MYDOS BASIC program
20 CLS
30 INPUT "What is your name"; N$
40 FOR I = 1 TO 5
50 COLOR I + 9
60 PRINT "Hello, "; N$; "! ("; I; ")"
70 NEXT I
80 COLOR 7
90 PRINT "Now try: EDIT \BASIC\HELLO.BAS"
