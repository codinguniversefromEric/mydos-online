-- MYDOS 線上排行榜：在 Supabase 的 SQL Editor 貼上整段，按 Run
-- （跟留言簿同一個專案，不用另外設定網址和金鑰）

-- 1. 分數資料表：只收三款遊戲，名字 1–16 字，分數有合理上限
--    SNAKE：場地 24×16 = 384 格，每個水果 10 分，最多 3840
--    2048：理論最高大約 390 萬；BLOCKS：給 1000 萬的寬鬆上限
--    CODEWORD：第 1 次就猜中是 1200，之後每多一次少 100
--    DEFRAG：10 關全滿分大約 10700
create table public.scores (
  id         bigint generated always as identity primary key,
  created_at timestamptz not null default now(),
  game       text not null check (game in ('SNAKE', 'BLOCKS', '2048', 'CODEWORD', 'DEFRAG')),
  name       text not null check (char_length(name) between 1 and 16 and name !~ '[[:cntrl:]]'),
  score      integer not null check (
               score > 0 and score <= case game when 'SNAKE' then 3840
                                                when '2048'  then 4000000
                                                when 'CODEWORD' then 1200
                                                when 'DEFRAG'   then 12000
                                                else 10000000 end)
);
create index scores_game_score on public.scores (game, score desc);

-- 2. Row Level Security：只能讀和新增，不能改、不能刪
alter table public.scores enable row level security;

create policy "Anyone can read scores"
  on public.scores for select to anon, authenticated using (true);

create policy "Anyone can submit a score"
  on public.scores for insert to anon, authenticated with check (true);

-- 3. 訪客只能填 game、name、score
revoke insert, update, delete, truncate on public.scores from anon, authenticated;
grant insert (game, name, score) on public.scores to anon, authenticated;
grant select on public.scores to anon, authenticated;

-- 4. 防洗版：全站每分鐘最多 30 筆
create or replace function public.scores_flood_guard() returns trigger
language plpgsql security definer set search_path = public as $$
begin
  if (select count(*) from public.scores where created_at > now() - interval '1 minute') >= 30 then
    raise exception 'High scores are busy, please try again in a minute';
  end if;
  return new;
end $$;

create trigger scores_flood
  before insert on public.scores
  for each row execute function public.scores_flood_guard();

-- 5. 叫 API 立刻認得這張新表
notify pgrst, 'reload schema';
