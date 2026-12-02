-- 已經執行過舊版 scores.sql 的人：貼上這段按 Run，排行榜就會接受 DEFRAG。
-- (Already ran an older scores.sql? Run this once so the board accepts DEFRAG.)
-- 第一次設定的人不用跑這個，直接跑 scores.sql 就好。
alter table public.scores drop constraint if exists scores_game_check;
alter table public.scores drop constraint if exists scores_check;
alter table public.scores add constraint scores_game_check
  check (game in ('SNAKE', 'BLOCKS', '2048', 'CODEWORD', 'DEFRAG'));
alter table public.scores add constraint scores_check
  check (score > 0 and score <= case game when 'SNAKE' then 3840
                                          when '2048'  then 4000000
                                          when 'CODEWORD' then 1200
                                          when 'DEFRAG'   then 12000
                                          else 10000000 end);
notify pgrst, 'reload schema';
