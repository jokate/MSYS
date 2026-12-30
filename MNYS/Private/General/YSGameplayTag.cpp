// Fill out your copyright notice in the Description page of Project Settings.


#include "General/YSGameplayTag.h"


namespace YSTags
{
	UE_DEFINE_GAMEPLAY_TAG(BlockInput, "Block.Input");
	UE_DEFINE_GAMEPLAY_TAG(BlockInputAction, "Block.Input.Action");
	UE_DEFINE_GAMEPLAY_TAG(BlockLockOn, "Block.LockOn");
	UE_DEFINE_GAMEPLAY_TAG(BlockTargetSwitchManual, "Block.TargetSwitch.Manual");
	UE_DEFINE_GAMEPLAY_TAG(BlockMemberSwitch, "Block.MemberSwitch");
	UE_DEFINE_GAMEPLAY_TAG(AcceptAbilityInput, "Accept.AbilityInput");
	
	UE_DEFINE_GAMEPLAY_TAG(Event_TraceStart, "Event.TraceStart");
	UE_DEFINE_GAMEPLAY_TAG(Event_TraceEnd, "Event.TraceEnd");
	UE_DEFINE_GAMEPLAY_TAG(Event_OnHit, "Event.OnHit");
	UE_DEFINE_GAMEPLAY_TAG(Event_ApplyVelocity, "Event.ApplyVelocity");
	UE_DEFINE_GAMEPLAY_TAG(Event_SpawnActor, "Event.SpawnActor");
	UE_DEFINE_GAMEPLAY_TAG(Event_RunEQS, "Event.RunEQS");
	
	UE_DEFINE_GAMEPLAY_TAG(Event_OnFatal, "Event.OnFatal");
	UE_DEFINE_GAMEPLAY_TAG(Event_OnDead, "Event.OnDead");
	UE_DEFINE_GAMEPLAY_TAG(Event_OnKill, "Event.OnKill");
	UE_DEFINE_GAMEPLAY_TAG(Event_DeathComplete, "Event.DeathComplete");
	UE_DEFINE_GAMEPLAY_TAG(Event_JustAvoid, "Event.JustAvoid");
	UE_DEFINE_GAMEPLAY_TAG(Event_Attack_Activate, "Event.Attack.Activate");
	UE_DEFINE_GAMEPLAY_TAG(Event_TagEnter, "Event.TagEnter");
	UE_DEFINE_GAMEPLAY_TAG(Event_PushCamera, "Event.PushCamera");
	UE_DEFINE_GAMEPLAY_TAG(Event_PopCamera, "Event.PopCamera");
	UE_DEFINE_GAMEPLAY_TAG(Event_AimStart, "Event.AimStart");
	UE_DEFINE_GAMEPLAY_TAG(Event_AimStop, "Event.AimStop");
	UE_DEFINE_GAMEPLAY_TAG(Event_ConsumeResource, "Event.ConsumeResource");
	UE_DEFINE_GAMEPLAY_TAG(Event_Record, "Event.Record");
	UE_DEFINE_GAMEPLAY_TAG(Event_Replay, "Event.Replay");
	UE_DEFINE_GAMEPLAY_TAG(Event_DeployEcho, "Event.DeployEcho");
	UE_DEFINE_GAMEPLAY_TAG(Event_OnLand, "Event.OnLand");
	UE_DEFINE_GAMEPLAY_TAG(Event_GroggyBroken, "Event.Groggy.Broken");
	
	UE_DEFINE_GAMEPLAY_TAG(Hit_Normal, "Hit.Normal");
	UE_DEFINE_GAMEPLAY_TAG(Hit_Big, "Hit.Big");
	UE_DEFINE_GAMEPLAY_TAG(Hit_Medium, "Hit.Medium");
	
	UE_DEFINE_GAMEPLAY_TAG(Direction_Forward,  "Direction.Forward");
	UE_DEFINE_GAMEPLAY_TAG(Direction_Backward, "Direction.Backward");
	UE_DEFINE_GAMEPLAY_TAG(Direction_Left,     "Direction.Left");
	UE_DEFINE_GAMEPLAY_TAG(Direction_Right,    "Direction.Right");
	
	UE_DEFINE_GAMEPLAY_TAG(JustAvoid_Window, "JustAvoid.Window");
	UE_DEFINE_GAMEPLAY_TAG(Invincible, "Invincible");
	
	
	UE_DEFINE_GAMEPLAY_TAG(Buff_JustAvoid, "Buff.JustAvoid");
	UE_DEFINE_GAMEPLAY_TAG(Passive_RelativeEvaluation, "Passive.RelativeEvaluation");

	UE_DEFINE_GAMEPLAY_TAG(Input_Phase_Pressed, "Input.Phase.Pressed");
	UE_DEFINE_GAMEPLAY_TAG(Input_Phase_Released, "Input.Phase.Released");
	UE_DEFINE_GAMEPLAY_TAG(Input_Phase_Held, "Input.Phase.Held");

	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_HP,  "Data.Stat.HP");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_MEL, "Data.Stat.MEL");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_RNG, "Data.Stat.RNG");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_AGI, "Data.Stat.AGI");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_SYN, "Data.Stat.SYN");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_SCL, "Data.Stat.SCL");
	UE_DEFINE_GAMEPLAY_TAG(Data_Stat_RangeAttackCount, "Data.Stat.RangeAttackCount");

	UE_DEFINE_GAMEPLAY_TAG(Data_Groggy_Damage, "Data.Groggy.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Data_Groggy_SwitchEntryDamage, "Data.Groggy.SwitchEntryDamage");
	UE_DEFINE_GAMEPLAY_TAG(Data_Groggy_BreakDuration, "Data.Groggy.BreakDuration");
	UE_DEFINE_GAMEPLAY_TAG(Data_Groggy_DamageTakenMultiplier, "Data.Groggy.DamageTakenMultiplier");
	UE_DEFINE_GAMEPLAY_TAG(Data_Multiplier, "Data.Multiplier");
	
	UE_DEFINE_GAMEPLAY_TAG(State_Resource_Empty, "State.Resource.Empty");
	UE_DEFINE_GAMEPLAY_TAG(State_Resource_NotFull, "State.Resource.NotFull");

	UE_DEFINE_GAMEPLAY_TAG(State_Save_Pending, "State.Save.Pending");
	UE_DEFINE_GAMEPLAY_TAG(State_Save_HasSlot, "State.Save.HasSlot");
	UE_DEFINE_GAMEPLAY_TAG(State_Save_Full, "State.Save.Full");
	UE_DEFINE_GAMEPLAY_TAG(State_Echo, "State.Echo");
	UE_DEFINE_GAMEPLAY_TAG(State_Save_TripleEcho, "State.Save.TripleEcho");

	UE_DEFINE_GAMEPLAY_TAG(State_Groggy_Broken, "State.Groggy.Broken");
	UE_DEFINE_GAMEPLAY_TAG(State_Airborne, "State.Airborne");
	UE_DEFINE_GAMEPLAY_TAG(State_Down, "State.Down");

	UE_DEFINE_GAMEPLAY_TAG(AISuppress, "AI.Suppress");
	UE_DEFINE_GAMEPLAY_TAG(AISuppress_HitReact, "AI.Suppress.HitReact");
	UE_DEFINE_GAMEPLAY_TAG(AISuppress_Skill, "AI.Suppress.Skill");

	UE_DEFINE_GAMEPLAY_TAG(AIFlow, "AI.Flow");

	UE_DEFINE_GAMEPLAY_TAG(World_AISuppress, "World.AI.Suppress");
	UE_DEFINE_GAMEPLAY_TAG(World_AISuppress_Cinematic, "World.AI.Suppress.Cinematic");
}