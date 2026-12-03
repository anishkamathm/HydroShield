-- Run once in the Supabase SQL editor or via supabase db push.
create table public.operators(user_id uuid primary key references auth.users(id) on delete cascade);
create table public.devices(id text primary key,name text not null,last_seen_at timestamptz);
create table public.monitoring_settings(device_id text primary key references public.devices(id),tds_good numeric not null default 400,tds_max numeric not null default 500,clarity_good numeric not null default 70,clarity_min numeric not null default 50,stale_seconds integer not null default 45,check(tds_good>=0 and tds_good<tds_max and tds_max<=5000),check(clarity_min>=0 and clarity_min<clarity_good and clarity_good<=100),check(stale_seconds between 30 and 600));
create table public.sensor_readings(id bigint generated always as identity primary key,device_id text not null references public.devices(id),created_at timestamptz not null default now(),temperature double precision,tds double precision,clarity double precision,led boolean not null,temperature_valid boolean not null,tds_valid boolean not null,clarity_valid boolean not null,quality text not null check(quality in ('good','caution','poor','unknown')),check((temperature_valid and temperature is not null and temperature between -55 and 125) or (not temperature_valid and temperature is null)),check((tds_valid and tds is not null and tds between 0 and 10000) or (not tds_valid and tds is null)),check((clarity_valid and clarity is not null and clarity between 0 and 100) or (not clarity_valid and clarity is null)));
create index readings_device_time on public.sensor_readings(device_id,created_at desc,id desc);
create table public.alert_incidents(id bigint generated always as identity primary key,device_id text not null references public.devices(id),detected_at timestamptz not null,resolved_at timestamptz,acknowledged_at timestamptz,reasons text[] not null,reading_snapshot jsonb not null,check(resolved_at is null or resolved_at>=detected_at));
create unique index one_active_incident on public.alert_incidents(device_id) where resolved_at is null;
create index alerts_device_time on public.alert_incidents(device_id,detected_at desc);
insert into public.devices(id,name) values('hydroshield-esp32-01','ESP32 DevKit V1');
insert into public.monitoring_settings(device_id) values('hydroshield-esp32-01');
alter table public.operators enable row level security;
alter table public.devices enable row level security;
alter table public.monitoring_settings enable row level security;
alter table public.sensor_readings enable row level security;
alter table public.alert_incidents enable row level security;
create policy own_operator on public.operators for select to authenticated using(user_id=(select auth.uid()));
create policy readings_operator on public.sensor_readings for select to authenticated using(exists(select 1 from public.operators where user_id=(select auth.uid())));
create policy alerts_operator on public.alert_incidents for select to authenticated using(exists(select 1 from public.operators where user_id=(select auth.uid())));
create policy device_operator on public.devices for select to authenticated using(exists(select 1 from public.operators where user_id=(select auth.uid())));
create policy settings_operator on public.monitoring_settings for select to authenticated using(exists(select 1 from public.operators where user_id=(select auth.uid())));
revoke all on public.operators,public.devices,public.monitoring_settings,public.sensor_readings,public.alert_incidents from anon,authenticated;
grant select on public.operators,public.devices,public.monitoring_settings,public.sensor_readings,public.alert_incidents to authenticated;
grant all on public.operators,public.devices,public.monitoring_settings,public.sensor_readings,public.alert_incidents to service_role;
grant usage,select on all sequences in schema public to service_role;
alter publication supabase_realtime add table public.sensor_readings,public.alert_incidents;
create or replace function public.ingest_reading(p_device_id text,p_temperature double precision,p_tds double precision,p_clarity double precision,p_led boolean,p_temperature_valid boolean,p_tds_valid boolean,p_clarity_valid boolean) returns public.sensor_readings language plpgsql security invoker set search_path=public as $$
declare d public.devices%rowtype; cfg public.monitoring_settings%rowtype; r public.sensor_readings%rowtype; q text; why text[]:=array[]::text[]; stamp timestamptz;
begin
 select * into d from public.devices where id=p_device_id for update;
 if not found then raise exception 'unknown_device'; end if;
 stamp:=clock_timestamp();
 if d.last_seen_at is not null and stamp-d.last_seen_at<interval '2 seconds' then raise exception 'rate_limit'; end if;
 select * into strict cfg from public.monitoring_settings where device_id=p_device_id;
 if not(p_temperature_valid and p_tds_valid and p_clarity_valid) or p_temperature is null or p_tds is null or p_clarity is null then q:='unknown';
 elsif p_tds>cfg.tds_max or p_clarity<cfg.clarity_min then q:='poor';
 elsif p_tds>=cfg.tds_good or p_clarity<=cfg.clarity_good then q:='caution'; else q:='good'; end if;
 insert into public.sensor_readings(device_id,created_at,temperature,tds,clarity,led,temperature_valid,tds_valid,clarity_valid,quality) values(p_device_id,stamp,p_temperature,p_tds,p_clarity,p_led,p_temperature_valid,p_tds_valid,p_clarity_valid,q) returning * into r;
 update public.devices set last_seen_at=stamp where id=p_device_id;
 if q='poor' then
  if p_tds>cfg.tds_max then why:=array_append(why,'TDS exceeds '||cfg.tds_max||' ppm');end if;
  if p_clarity<cfg.clarity_min then why:=array_append(why,'Clarity below '||cfg.clarity_min||'%');end if;
  insert into public.alert_incidents(device_id,detected_at,reasons,reading_snapshot) values(p_device_id,stamp,why,jsonb_build_object('tds',p_tds,'clarity',p_clarity,'temperature',p_temperature,'alert',p_led)) on conflict(device_id) where resolved_at is null do nothing;
 elsif q in ('good','caution') then update public.alert_incidents set resolved_at=stamp where device_id=p_device_id and resolved_at is null;end if;
 return r;
end;$$;
revoke all on function public.ingest_reading(text,double precision,double precision,double precision,boolean,boolean,boolean,boolean) from public,anon,authenticated;
grant execute on function public.ingest_reading(text,double precision,double precision,double precision,boolean,boolean,boolean,boolean) to service_role;
