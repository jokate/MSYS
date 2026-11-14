// Fill out your copyright notice in the Description page of Project Settings.


#include "Playback/YSPlaybackGraphScript.h"

#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/AbilityComponent/YSPlaybackAction.h"
#include "Ability/AbilityComponent/YSPlaybackGraphAsset.h"
#include "Ability/AbilityComponent/YSPlaybackTask.h"
#include "Dom/JsonObject.h"
#include "EdGraph/EdGraph.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "GraphEditor.h"
#include "ImageUtils.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Playback/YSPlaybackGraphCompiler.h"
#include "Playback/YSPlaybackGraphEditor.h"
#include "Playback/YSPlaybackGraphNode.h"
#include "ScopedTransaction.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/StructOnScope.h"

#define LOCTEXT_NAMESPACE "YSPlaybackGraphScript"

namespace YSPlaybackGraphJson
{
	static const TCHAR* ClassKey = TEXT("$class");
	static const TCHAR* StructKey = TEXT("$struct");
	static const TCHAR* EndName = TEXT("End");
	static const TCHAR* StayName = TEXT("Stay");
	static constexpr int32 StateSpacingX = 420;

	struct FContext
	{
		TArray<FString> Errors;
		TArray<FString> Warnings;

		// 그래프에서는 화살표만이 경로의 출처라 상태 · 묶음 쪽 경로 칸은 쓰지도 받지도 않는다. 컴파일 산출물을 볼 때만 끈다.
		bool bSkipTaskRoutes = true;
	};

	// 화살표에서 구워지는 칸. Task 출력 경로와 묶음 진입 경로.
	static bool IsBakedRoutes(const FProperty* Property)
	{
		if (Property->GetFName() == GET_MEMBER_NAME_CHECKED(UYSPlaybackTask, OutputRoutes) && Property->GetOwnerClass() == UYSPlaybackTask::StaticClass())
		{
			return true;
		}

		return Property->GetFName() == GET_MEMBER_NAME_CHECKED(UYSPlaybackGroup, EntryRoutes) && Property->GetOwnerClass() == UYSPlaybackGroup::StaticClass();
	}

	static bool IsInstancedObject(const FProperty* Property)
	{
		const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property);

		if (ObjectProperty == nullptr || ObjectProperty->PropertyClass == nullptr)
		{
			return false;
		}

		return ObjectProperty->HasAnyPropertyFlags(CPF_InstancedReference | CPF_PersistentInstance)
			|| ObjectProperty->PropertyClass->HasAnyClassFlags(CLASS_EditInlineNew | CLASS_DefaultToInstanced);
	}

	static bool IsInstancedStruct(const FProperty* Property)
	{
		const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
		return StructProperty != nullptr && StructProperty->Struct == FInstancedStruct::StaticStruct();
	}

	// 안쪽에 인스턴스 오브젝트나 FInstancedStruct 가 있으면 텍스트 한 줄로는 왕복이 안 돼 칸별로 편다.
	static bool NeedsDeep(const FProperty* Property, int32 Depth = 0)
	{
		if (Depth > 8)
		{
			return false;
		}

		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			return NeedsDeep(ArrayProperty->Inner, Depth + 1);
		}

		if (IsInstancedObject(Property) || IsInstancedStruct(Property))
		{
			return true;
		}

		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
			{
				if (NeedsDeep(*It, Depth + 1))
				{
					return true;
				}
			}
		}

		return false;
	}

	static UScriptStruct* FindBaseStruct(const FProperty* Property)
	{
		const FString* BaseStructPath = Property->FindMetaData(TEXT("BaseStruct"));

		if (BaseStructPath == nullptr)
		{
			if (const FProperty* OwnerProperty = Property->GetOwner<FProperty>())
			{
				BaseStructPath = OwnerProperty->FindMetaData(TEXT("BaseStruct"));
			}
		}

		return BaseStructPath != nullptr ? LoadObject<UScriptStruct>(nullptr, **BaseStructPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	}

	static TSharedPtr<FJsonValue> ExportValue(const FProperty* Property, const void* Value, FContext& Context);

	static void ExportFields(const UStruct* Type, const void* Data, const void* Defaults, FJsonObject& Out, FContext& Context)
	{
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			const FProperty* Property = *It;

			if (Property->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated) || (Context.bSkipTaskRoutes && IsBakedRoutes(Property)))
			{
				continue;
			}

			const void* Value = Property->ContainerPtrToValuePtr<void>(Data);

			if (Defaults != nullptr && Property->Identical(Value, Property->ContainerPtrToValuePtr<void>(Defaults), PPF_DeepComparison))
			{
				continue;
			}

			Out.SetField(Property->GetName(), ExportValue(Property, Value, Context));
		}
	}

	static TSharedPtr<FJsonObject> ExportObject(const UObject* Object, FContext& Context)
	{
		TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->SetStringField(ClassKey, Object->GetClass()->GetPathName());
		ExportFields(Object->GetClass(), Object, Object->GetClass()->GetDefaultObject(), *Out, Context);
		return Out;
	}

	static TSharedPtr<FJsonObject> ExportStruct(const UScriptStruct* Struct, const void* Data, FContext& Context)
	{
		TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
		const FStructOnScope Defaults(Struct);
		ExportFields(Struct, Data, Defaults.GetStructMemory(), *Out, Context);
		return Out;
	}

	static TSharedPtr<FJsonValue> ExportValue(const FProperty* Property, const void* Value, FContext& Context)
	{
		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			TArray<TSharedPtr<FJsonValue>> Items;
			FScriptArrayHelper Helper(ArrayProperty, Value);

			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				Items.Add(ExportValue(ArrayProperty->Inner, Helper.GetRawPtr(Index), Context));
			}

			return MakeShared<FJsonValueArray>(Items);
		}

		if (IsInstancedObject(Property))
		{
			const UObject* Object = CastFieldChecked<FObjectPropertyBase>(Property)->GetObjectPropertyValue(Value);
			return Object != nullptr ? StaticCastSharedRef<FJsonValue>(MakeShared<FJsonValueObject>(ExportObject(Object, Context))) : MakeShared<FJsonValueNull>();
		}

		if (IsInstancedStruct(Property))
		{
			const FInstancedStruct& Instance = *static_cast<const FInstancedStruct*>(Value);

			if (Instance.IsValid() == false)
			{
				return MakeShared<FJsonValueNull>();
			}

			TSharedPtr<FJsonObject> Out = ExportStruct(Instance.GetScriptStruct(), Instance.GetMemory(), Context);
			Out->SetStringField(StructKey, Instance.GetScriptStruct()->GetPathName());
			return MakeShared<FJsonValueObject>(Out);
		}

		if (NeedsDeep(Property))
		{
			return MakeShared<FJsonValueObject>(ExportStruct(CastFieldChecked<FStructProperty>(Property)->Struct, Value, Context));
		}

		if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
		{
			return MakeShared<FJsonValueBoolean>(BoolProperty->GetPropertyValue(Value));
		}

		if (const FNumericProperty* NumericProperty = CastField<FNumericProperty>(Property); NumericProperty != nullptr && NumericProperty->IsEnum() == false)
		{
			return MakeShared<FJsonValueNumber>(NumericProperty->IsFloatingPoint()
				? NumericProperty->GetFloatingPointPropertyValue(Value)
				: static_cast<double>(NumericProperty->GetSignedIntPropertyValue(Value)));
		}

		FString Text;
		Property->ExportTextItem_Direct(Text, Value, nullptr, nullptr, PPF_None);
		return MakeShared<FJsonValueString>(Text);
	}

	static void ImportValue(const FProperty* Property, void* Value, const TSharedPtr<FJsonValue>& Json, UObject* Outer, const FString& Path, FContext& Context);

	static void ImportFields(const UStruct* Type, void* Data, const FJsonObject& In, UObject* Outer, const FString& Path, FContext& Context)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : In.Values)
		{
			if (Pair.Key.StartsWith(TEXT("$")))
			{
				continue;
			}

			const FProperty* Property = FindFProperty<FProperty>(Type, *Pair.Key);
			const FString FieldPath = Path + TEXT(".") + Pair.Key;

			if (Property == nullptr)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : %s 에 이 칸이 없다"), *FieldPath, *Type->GetName()));
				continue;
			}

			if (IsBakedRoutes(Property))
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 경로는 transitions 로 넣는다"), *FieldPath));
				continue;
			}

			ImportValue(Property, Property->ContainerPtrToValuePtr<void>(Data), Pair.Value, Outer, FieldPath, Context);
		}
	}

	static UObject* ImportObject(const TSharedPtr<FJsonValue>& Json, UClass* BaseClass, UObject* Outer, const FString& Path, FContext& Context)
	{
		const TSharedPtr<FJsonObject>* In = nullptr;
		FString ClassPath;

		if (Json->TryGetObject(In) == false || (*In)->TryGetStringField(ClassKey, ClassPath) == false)
		{
			Context.Errors.Add(FString::Printf(TEXT("%s : {\"$class\": ...} 오브젝트여야 한다"), *Path));
			return nullptr;
		}

		UClass* Class = LoadObject<UClass>(nullptr, *ClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

		if (Class == nullptr || Class->IsChildOf(BaseClass) == false || Class->HasAnyClassFlags(CLASS_Abstract))
		{
			Context.Errors.Add(FString::Printf(TEXT("%s : '%s' 는 %s 의 구체 클래스가 아니다"), *Path, *ClassPath, *BaseClass->GetName()));
			return nullptr;
		}

		UObject* Object = NewObject<UObject>(Outer, Class, NAME_None, RF_Transactional);
		ImportFields(Class, Object, **In, Object, Path, Context);
		return Object;
	}

	static void ImportValue(const FProperty* Property, void* Value, const TSharedPtr<FJsonValue>& Json, UObject* Outer, const FString& Path, FContext& Context)
	{
		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;

			if (Json->TryGetArray(Items) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 배열이어야 한다"), *Path));
				return;
			}

			FScriptArrayHelper Helper(ArrayProperty, Value);
			Helper.EmptyAndAddValues(Items->Num());

			for (int32 Index = 0; Index < Items->Num(); ++Index)
			{
				ImportValue(ArrayProperty->Inner, Helper.GetRawPtr(Index), (*Items)[Index], Outer, FString::Printf(TEXT("%s[%d]"), *Path, Index), Context);
			}

			return;
		}

		if (IsInstancedObject(Property))
		{
			const FObjectPropertyBase* ObjectProperty = CastFieldChecked<FObjectPropertyBase>(Property);
			ObjectProperty->SetObjectPropertyValue(Value, Json->IsNull() ? nullptr : ImportObject(Json, ObjectProperty->PropertyClass, Outer, Path, Context));
			return;
		}

		if (IsInstancedStruct(Property))
		{
			FInstancedStruct& Instance = *static_cast<FInstancedStruct*>(Value);

			if (Json->IsNull())
			{
				Instance.Reset();
				return;
			}

			const TSharedPtr<FJsonObject>* In = nullptr;
			FString StructPath;

			if (Json->TryGetObject(In) == false || (*In)->TryGetStringField(StructKey, StructPath) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : {\"$struct\": ...} 오브젝트여야 한다"), *Path));
				return;
			}

			UScriptStruct* Struct = LoadObject<UScriptStruct>(nullptr, *StructPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			const UScriptStruct* BaseStruct = FindBaseStruct(Property);

			if (Struct == nullptr || (BaseStruct != nullptr && (Struct->IsChildOf(BaseStruct) == false || Struct == BaseStruct)))
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : '%s' 는 %s 의 하위 구조체가 아니다"), *Path, *StructPath, BaseStruct != nullptr ? *BaseStruct->GetName() : TEXT("구조체")));
				return;
			}

			Instance.InitializeAs(Struct);
			ImportFields(Struct, Instance.GetMutableMemory(), **In, Outer, Path, Context);
			return;
		}

		if (NeedsDeep(Property))
		{
			const TSharedPtr<FJsonObject>* In = nullptr;

			if (Json->TryGetObject(In) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 오브젝트여야 한다"), *Path));
				return;
			}

			ImportFields(CastFieldChecked<FStructProperty>(Property)->Struct, Value, **In, Outer, Path, Context);
			return;
		}

		FString Text;

		if (Json->TryGetString(Text) == false)
		{
			Context.Errors.Add(FString::Printf(TEXT("%s : 글 · 숫자 · 참거짓이어야 한다"), *Path));
			return;
		}

		FOutputDeviceNull ErrorSink;

		if (Property->ImportText_Direct(*Text, Value, Outer, PPF_None, &ErrorSink) == nullptr)
		{
			Context.Errors.Add(FString::Printf(TEXT("%s : '%s' 를 %s 값으로 읽지 못했다"), *Path, *Text, *Property->GetCPPType()));
		}
	}

	static FString ToJsonString(const TSharedRef<FJsonObject>& Object, bool bPretty)
	{
		FString Out;

		if (bPretty)
		{
			FJsonSerializer::Serialize(Object, TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out));
		}
		else
		{
			FJsonSerializer::Serialize(Object, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
		}

		return Out;
	}

	static TArray<TSharedPtr<FJsonValue>> ToJsonStrings(const TArray<FString>& Lines)
	{
		TArray<TSharedPtr<FJsonValue>> Out;

		for (const FString& Line : Lines)
		{
			Out.Add(MakeShared<FJsonValueString>(Line));
		}

		return Out;
	}

	static TArray<TSharedPtr<FJsonValue>> ToJsonPosition(const UEdGraphNode& Node)
	{
		return { MakeShared<FJsonValueNumber>(Node.NodePosX), MakeShared<FJsonValueNumber>(Node.NodePosY) };
	}

	static bool ReadPair(const FJsonObject& In, const TCHAR* Field, int32& OutX, int32& OutY)
	{
		const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;

		if (In.TryGetArrayField(Field, Pair) == false || Pair->Num() != 2)
		{
			return false;
		}

		OutX = static_cast<int32>((*Pair)[0]->AsNumber());
		OutY = static_cast<int32>((*Pair)[1]->AsNumber());
		return true;
	}

	static TOptional<FIntPoint> ReadPoint(const FJsonObject& In, const TCHAR* Field)
	{
		FIntPoint Point;

		if (ReadPair(In, Field, Point.X, Point.Y) == false)
		{
			return TOptional<FIntPoint>();
		}

		return Point;
	}

	// 종료 · 유지 노드는 이름이 없어 출발 상태에 자리를 매단다. 출발 상태마다 하나씩이라 처음 만난 것을 쓴다.
	static void WriteFlowNodePositions(const UYSPlaybackGraphNode_Base& Source, FJsonObject& Out)
	{
		TArray<UYSPlaybackGraphNode_Transition*> Outgoing;
		FYSPlaybackGraphCompiler::GatherOutgoingTransitions(Source, Outgoing);

		for (const UYSPlaybackGraphNode_Transition* TransitionNode : Outgoing)
		{
			const UYSPlaybackGraphNode_Base* Target = TransitionNode->GetTargetNode();

			if (Target == nullptr)
			{
				continue;
			}

			if (Target->IsA<UYSPlaybackGraphNode_Exit>() && Out.HasField(TEXT("exit_pos")) == false)
			{
				Out.SetArrayField(TEXT("exit_pos"), ToJsonPosition(*Target));
				continue;
			}

			if (Target->IsA<UYSPlaybackGraphNode_Stay>() && Out.HasField(TEXT("stay_pos")) == false)
			{
				Out.SetArrayField(TEXT("stay_pos"), ToJsonPosition(*Target));
			}
		}
	}

	static bool ReadPosition(const FJsonObject& In, int32& OutX, int32& OutY)
	{
		return ReadPair(In, TEXT("pos"), OutX, OutY);
	}

	static const FArrayProperty* TransitionArrayProperty(FName Name)
	{
		return FindFProperty<FArrayProperty>(UYSPlaybackGraphNode_Transition::StaticClass(), Name);
	}

	// 컴파일러와 같은 순서 — 이 순서로 다시 만들면 컴파일된 노드 번호가 그대로다.
	static TArray<UYSPlaybackGraphNode_State*> GatherStatesInCompileOrder(const UEdGraph& Graph)
	{
		TArray<UYSPlaybackGraphNode_State*> Compiled;
		TArray<UYSPlaybackGraphNode_State*> Empty;
		UYSPlaybackGraphNode_State* EntryState = nullptr;

		for (UEdGraphNode* Node : Graph.Nodes)
		{
			if (UYSPlaybackGraphNode_State* StateNode = Cast<UYSPlaybackGraphNode_State>(Node))
			{
				(StateNode->Playback != nullptr ? Compiled : Empty).Add(StateNode);
			}
			else if (const UYSPlaybackGraphNode_Entry* EntryNode = Cast<UYSPlaybackGraphNode_Entry>(Node); EntryNode != nullptr && EntryState == nullptr)
			{
				const UEdGraphPin* OutputPin = EntryNode->GetOutputPin();

				if (OutputPin != nullptr && OutputPin->LinkedTo.Num() > 0)
				{
					EntryState = Cast<UYSPlaybackGraphNode_State>(OutputPin->LinkedTo[0]->GetOwningNode());
				}
			}
		}

		const int32 EntryIndex = Compiled.IndexOfByKey(EntryState);

		if (EntryIndex > 0)
		{
			Compiled.Swap(0, EntryIndex);
		}

		Compiled.Append(Empty);
		return Compiled;
	}

	static TSharedRef<FJsonObject> ExportGraph(const UYSPlaybackGraphAsset& Asset, FContext& Context)
	{
		TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetNumberField(TEXT("version"), 1);

		if (Asset.EdGraph == nullptr)
		{
			Context.Errors.Add(TEXT("그래프가 없다"));
			return Root;
		}

		const TArray<UYSPlaybackGraphNode_State*> StateNodes = GatherStatesInCompileOrder(*Asset.EdGraph);
		TMap<const UYSPlaybackGraphNode_Base*, FString> Names;
		TSet<FString> UsedNames = { EndName, StayName };
		TArray<TSharedPtr<FJsonValue>> States;

		for (int32 Index = 0; Index < StateNodes.Num(); ++Index)
		{
			const UYSPlaybackGraphNode_State* StateNode = StateNodes[Index];
			FString Name = StateNode->StateName.IsEmpty() ? FString::Printf(TEXT("S%d"), Index) : StateNode->StateName;

			if (UsedNames.Contains(Name))
			{
				const FString Unique = FString::Printf(TEXT("%s_%d"), *Name, Index);
				Context.Warnings.Add(FString::Printf(TEXT("상태 이름 '%s' 가 겹쳐 '%s' 로 내보냄 — 다시 넣으면 노드 제목이 바뀐다"), *Name, *Unique));
				Name = Unique;
			}

			UsedNames.Add(Name);
			Names.Add(StateNode, Name);

			TSharedPtr<FJsonObject> State = MakeShared<FJsonObject>();
			State->SetStringField(TEXT("name"), Name);
			State->SetArrayField(TEXT("pos"), ToJsonPosition(*StateNode));
			State->SetField(TEXT("playback"), StateNode->Playback != nullptr
				? StaticCastSharedRef<FJsonValue>(MakeShared<FJsonValueObject>(ExportObject(StateNode->Playback, Context)))
				: MakeShared<FJsonValueNull>());

			if (StateNode->IsA<UYSPlaybackGraphNode_Group>())
			{
				State->SetArrayField(TEXT("size"), { MakeShared<FJsonValueNumber>(StateNode->NodeWidth), MakeShared<FJsonValueNumber>(StateNode->NodeHeight) });
			}

			WriteFlowNodePositions(*StateNode, *State);
			States.Add(MakeShared<FJsonValueObject>(State));
		}

		// 묶음 입구는 이름이 없어 순서대로 붙인다. 소속은 pos 로 정해진다.
		TArray<const UYSPlaybackGraphNode_Base*> Sources(StateNodes);
		TArray<TSharedPtr<FJsonValue>> Entries;

		for (const UEdGraphNode* Node : Asset.EdGraph->Nodes)
		{
			const UYSPlaybackGraphNode_GroupEntry* EntryNode = Cast<UYSPlaybackGraphNode_GroupEntry>(Node);

			if (EntryNode == nullptr)
			{
				continue;
			}

			FString Name = FString::Printf(TEXT("Entry%d"), Entries.Num());

			if (UsedNames.Contains(Name))
			{
				Name = FString::Printf(TEXT("Entry%d_%d"), Entries.Num(), StateNodes.Num());
			}

			UsedNames.Add(Name);
			Names.Add(EntryNode, Name);
			Sources.Add(EntryNode);

			TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("name"), Name);
			Entry->SetArrayField(TEXT("pos"), ToJsonPosition(*EntryNode));
			Entries.Add(MakeShared<FJsonValueObject>(Entry));
		}

		const FArrayProperty* ConditionsProperty = TransitionArrayProperty(GET_MEMBER_NAME_CHECKED(UYSPlaybackGraphNode_Transition, TransitionConditions));
		const FArrayProperty* ActionsProperty = TransitionArrayProperty(GET_MEMBER_NAME_CHECKED(UYSPlaybackGraphNode_Transition, Actions));
		TArray<TSharedPtr<FJsonValue>> Transitions;

		for (const UYSPlaybackGraphNode_Base* SourceNode : Sources)
		{
			TArray<UYSPlaybackGraphNode_Transition*> Outgoing;
			FYSPlaybackGraphCompiler::GatherOutgoingTransitions(*SourceNode, Outgoing);

			for (const UYSPlaybackGraphNode_Transition* TransitionNode : Outgoing)
			{
				const UYSPlaybackGraphNode_Base* Target = TransitionNode->GetTargetNode();
				FString To = EndName;

				if (const UYSPlaybackGraphNode_State* NextState = Cast<UYSPlaybackGraphNode_State>(Target))
				{
					To = Names.FindRef(NextState);
				}
				else if (Target != nullptr && Target->IsA<UYSPlaybackGraphNode_Stay>())
				{
					To = StayName;
				}

				TSharedPtr<FJsonObject> Transition = MakeShared<FJsonObject>();
				Transition->SetStringField(TEXT("from"), Names.FindRef(SourceNode));
				Transition->SetNumberField(TEXT("task"), TransitionNode->TaskIndex);
				Transition->SetNumberField(TEXT("output"), TransitionNode->OutputIndex);
				Transition->SetStringField(TEXT("to"), To);
				Transition->SetNumberField(TEXT("priority"), TransitionNode->PriorityOrder);
				Transition->SetField(TEXT("conditions"), ExportValue(ConditionsProperty, &TransitionNode->TransitionConditions, Context));
				Transition->SetField(TEXT("actions"), ExportValue(ActionsProperty, &TransitionNode->Actions, Context));
				Transition->SetArrayField(TEXT("pos"), ToJsonPosition(*TransitionNode));
				Transitions.Add(MakeShared<FJsonValueObject>(Transition));
			}
		}

		Root->SetArrayField(TEXT("states"), States);
		Root->SetArrayField(TEXT("entries"), Entries);
		Root->SetArrayField(TEXT("transitions"), Transitions);
		return Root;
	}

	static void WriteCompileResult(const UYSPlaybackGraphAsset& Asset, FJsonObject& Out)
	{
		int32 Routes = 0;
		int32 EntryRoutes = 0;
		int32 Conditions = 0;
		int32 Actions = 0;

		FContext Context;
		Context.bSkipTaskRoutes = false;
		TSharedRef<FJsonObject> Compiled = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Nodes;

		for (const UYSAbilityPlaybackBase* Playback : Asset.Playbacks)
		{
			if (Playback == nullptr)
			{
				Nodes.Add(MakeShared<FJsonValueNull>());
				continue;
			}

			Nodes.Add(MakeShared<FJsonValueObject>(ExportObject(Playback, Context)));

			for (const UYSPlaybackTask* Task : Playback->Tasks)
			{
				if (Task == nullptr)
				{
					continue;
				}

				for (const FYSPlaybackOutputRoutes& Output : Task->OutputRoutes)
				{
					for (const FYSPlaybackRoute& Route : Output.Routes)
					{
						++Routes;
						Conditions += Route.Conditions.Num();
						Actions += Route.Actions.Num();
					}
				}
			}

			const UYSPlaybackGroup* Group = Cast<UYSPlaybackGroup>(Playback);

			if (Group == nullptr)
			{
				continue;
			}

			for (const FYSPlaybackRoute& Route : Group->EntryRoutes)
			{
				++EntryRoutes;
				Conditions += Route.Conditions.Num();
				Actions += Route.Actions.Num();
			}
		}

		Compiled->SetArrayField(TEXT("nodes"), Nodes);

		Out.SetNumberField(TEXT("nodes"), Asset.Playbacks.Num());
		Out.SetNumberField(TEXT("routes"), Routes);
		Out.SetNumberField(TEXT("entry_routes"), EntryRoutes);
		Out.SetNumberField(TEXT("conditions"), Conditions);
		Out.SetNumberField(TEXT("actions"), Actions);
		Out.SetNumberField(TEXT("compile_serial"), Asset.CompileSerial);
		// 애셋 경로가 안 섞이도록 내용만으로 뽑는다 — 복제본끼리 컴파일 결과가 같은지 이 값 하나로 본다.
		Out.SetStringField(TEXT("digest"), FMD5::HashAnsiString(*ToJsonString(Compiled, false)));
	}

	struct FParsedTransition
	{
		int32 From = INDEX_NONE;

		// 묶음 입구에서 나가면 From 대신 이 번호를 쓴다.
		int32 FromEntry = INDEX_NONE;

		int32 To = INDEX_NONE;
		bool bStay = false;
		int32 TaskIndex = 0;
		int32 OutputIndex = 0;
		int32 Priority = 0;
		bool bHasPosition = false;
		int32 PosX = 0;
		int32 PosY = 0;
		TArray<FInstancedStruct> Conditions;
		TArray<TObjectPtr<UYSPlaybackAction>> Actions;
	};

	struct FParsedState
	{
		FString Name;
		bool bHasPosition = false;
		int32 PosX = 0;
		int32 PosY = 0;
		bool bHasSize = false;
		int32 Width = 0;
		int32 Height = 0;
		TOptional<FIntPoint> ExitPosition;
		TOptional<FIntPoint> StayPosition;
		TObjectPtr<UYSAbilityPlaybackBase> Playback;
	};

	struct FParsedEntry
	{
		FString Name;
		int32 PosX = 0;
		int32 PosY = 0;
	};

	// 묶음 입구는 자리로 소속이 정해져서 pos 가 꼭 있어야 한다.
	static void ParseEntries(const FJsonObject& Root, TSet<FString>& UsedNames, TArray<FParsedEntry>& OutEntries, FContext& Context)
	{
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;

		if (Root.TryGetArrayField(TEXT("entries"), Entries) == false)
		{
			return;
		}

		for (int32 Index = 0; Index < Entries->Num(); ++Index)
		{
			const FString Path = FString::Printf(TEXT("entries[%d]"), Index);
			const TSharedPtr<FJsonObject>* In = nullptr;
			FParsedEntry Entry;

			if ((*Entries)[Index]->TryGetObject(In) == false || (*In)->TryGetStringField(TEXT("name"), Entry.Name) == false || Entry.Name.IsEmpty())
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : name 이 있는 오브젝트여야 한다"), *Path));
				continue;
			}

			if (UsedNames.Contains(Entry.Name))
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 이름 '%s' 가 겹치거나 예약어(End · Stay)다"), *Path, *Entry.Name));
				continue;
			}

			if (ReadPosition(**In, Entry.PosX, Entry.PosY) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : pos 가 있어야 묶음 소속이 정해진다"), *Path));
				continue;
			}

			UsedNames.Add(Entry.Name);
			OutEntries.Add(Entry);
		}
	}

	static void ParseGraph(const FJsonObject& Root, TArray<FParsedState>& OutStates, TArray<FParsedEntry>& OutEntries, TArray<FParsedTransition>& OutTransitions, FContext& Context)
	{
		const TArray<TSharedPtr<FJsonValue>>* States = nullptr;

		if (Root.TryGetArrayField(TEXT("states"), States) == false || States->Num() == 0)
		{
			Context.Errors.Add(TEXT("states : 상태가 하나 이상 있어야 한다"));
			return;
		}

		TMap<FString, int32> NameToIndex;

		for (int32 Index = 0; Index < States->Num(); ++Index)
		{
			const FString Path = FString::Printf(TEXT("states[%d]"), Index);
			const TSharedPtr<FJsonObject>* In = nullptr;
			FParsedState& State = OutStates.AddDefaulted_GetRef();

			if ((*States)[Index]->TryGetObject(In) == false || (*In)->TryGetStringField(TEXT("name"), State.Name) == false || State.Name.IsEmpty())
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : name 이 있는 오브젝트여야 한다"), *Path));
				continue;
			}

			if (State.Name == EndName || State.Name == StayName || NameToIndex.Contains(State.Name))
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 이름 '%s' 가 겹치거나 예약어(End · Stay)다"), *Path, *State.Name));
				continue;
			}

			NameToIndex.Add(State.Name, Index);
			State.bHasPosition = ReadPosition(**In, State.PosX, State.PosY);
			State.bHasSize = ReadPair(**In, TEXT("size"), State.Width, State.Height);
			State.ExitPosition = ReadPoint(**In, TEXT("exit_pos"));
			State.StayPosition = ReadPoint(**In, TEXT("stay_pos"));

			const TSharedPtr<FJsonValue> PlaybackJson = (*In)->TryGetField(TEXT("playback"));

			if (PlaybackJson.IsValid() && PlaybackJson->IsNull() == false)
			{
				State.Playback = Cast<UYSAbilityPlaybackBase>(ImportObject(PlaybackJson, UYSAbilityPlaybackBase::StaticClass(), GetTransientPackage(), Path + TEXT(".playback"), Context));
			}

			// 기본 배치로 놓으면 묶음 상자가 옆 상태를 덮어 소속이 멋대로 생긴다.
			if (State.Playback != nullptr && State.Playback->IsGroup() && (State.bHasPosition == false || State.bHasSize == false))
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 묶음은 pos 와 size 가 있어야 한다"), *Path));
			}
		}

		TSet<FString> UsedNames = { EndName, StayName };

		for (const TPair<FString, int32>& Pair : NameToIndex)
		{
			UsedNames.Add(Pair.Key);
		}

		ParseEntries(Root, UsedNames, OutEntries, Context);

		TMap<FString, int32> EntryToIndex;

		for (int32 Index = 0; Index < OutEntries.Num(); ++Index)
		{
			EntryToIndex.Add(OutEntries[Index].Name, Index);
		}

		const FArrayProperty* ConditionsProperty = TransitionArrayProperty(GET_MEMBER_NAME_CHECKED(UYSPlaybackGraphNode_Transition, TransitionConditions));
		const FArrayProperty* ActionsProperty = TransitionArrayProperty(GET_MEMBER_NAME_CHECKED(UYSPlaybackGraphNode_Transition, Actions));
		const TArray<TSharedPtr<FJsonValue>>* Transitions = nullptr;

		if (Root.TryGetArrayField(TEXT("transitions"), Transitions) == false)
		{
			return;
		}

		for (int32 Index = 0; Index < Transitions->Num(); ++Index)
		{
			const FString Path = FString::Printf(TEXT("transitions[%d]"), Index);
			const TSharedPtr<FJsonObject>* In = nullptr;

			if ((*Transitions)[Index]->TryGetObject(In) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s : 오브젝트여야 한다"), *Path));
				continue;
			}

			FParsedTransition& Transition = OutTransitions.AddDefaulted_GetRef();
			FString From;
			FString To = EndName;
			(*In)->TryGetStringField(TEXT("from"), From);
			(*In)->TryGetStringField(TEXT("to"), To);
			(*In)->TryGetNumberField(TEXT("task"), Transition.TaskIndex);
			(*In)->TryGetNumberField(TEXT("output"), Transition.OutputIndex);
			(*In)->TryGetNumberField(TEXT("priority"), Transition.Priority);
			Transition.bHasPosition = ReadPosition(**In, Transition.PosX, Transition.PosY);

			if (const int32* FromIndex = NameToIndex.Find(From))
			{
				Transition.From = *FromIndex;
			}
			else if (const int32* FromEntry = EntryToIndex.Find(From))
			{
				Transition.FromEntry = *FromEntry;
			}
			else
			{
				Context.Errors.Add(FString::Printf(TEXT("%s.from : 상태나 묶음 입구 '%s' 가 없다"), *Path, *From));
			}

			// 진입 경로는 Task 출력이 아니다. 같은 묶음 안의 상태인지는 컴파일러가 본다.
			if (Transition.FromEntry != INDEX_NONE && NameToIndex.Contains(To) == false)
			{
				Context.Errors.Add(FString::Printf(TEXT("%s.to : 묶음 입구에서는 상태로만 간다"), *Path));
			}

			if (To == StayName)
			{
				Transition.bStay = true;
			}
			else if (To != EndName)
			{
				if (const int32* ToIndex = NameToIndex.Find(To))
				{
					Transition.To = *ToIndex;
				}
				else
				{
					Context.Errors.Add(FString::Printf(TEXT("%s.to : 상태 '%s' 가 없다 (End · Stay 도 된다)"), *Path, *To));
				}
			}

			if (OutStates.IsValidIndex(Transition.From) && OutStates[Transition.From].Playback != nullptr)
			{
				const TArray<TObjectPtr<UYSPlaybackTask>>& Tasks = OutStates[Transition.From].Playback->Tasks;
				const UYSPlaybackTask* Task = Tasks.IsValidIndex(Transition.TaskIndex) ? Tasks[Transition.TaskIndex].Get() : nullptr;

				if (Task == nullptr)
				{
					Context.Errors.Add(FString::Printf(TEXT("%s.task : '%s' 에 %d 번 태스크가 없다"), *Path, *From, Transition.TaskIndex));
				}
				else if (Transition.OutputIndex < 0 || Transition.OutputIndex >= Task->GetOutputCount())
				{
					Context.Errors.Add(FString::Printf(TEXT("%s.output : %s 의 출력은 0~%d 다"), *Path, *Task->GetClass()->GetName(), Task->GetOutputCount() - 1));
				}
			}

			if (const TSharedPtr<FJsonValue> ConditionsJson = (*In)->TryGetField(TEXT("conditions")))
			{
				ImportValue(ConditionsProperty, &Transition.Conditions, ConditionsJson, GetTransientPackage(), Path + TEXT(".conditions"), Context);
			}

			if (const TSharedPtr<FJsonValue> ActionsJson = (*In)->TryGetField(TEXT("actions")))
			{
				ImportValue(ActionsProperty, &Transition.Actions, ActionsJson, GetTransientPackage(), Path + TEXT(".actions"), Context);
			}
		}
	}

	template <typename NodeType>
	static NodeType* PlaceNode(UEdGraph& Graph, int32 PosX, int32 PosY)
	{
		FGraphNodeCreator<NodeType> Creator(Graph);
		NodeType* Node = Creator.CreateNode(false);
		Node->NodePosX = PosX;
		Node->NodePosY = PosY;
		Creator.Finalize();
		return Node;
	}

	// 묶음이면 묶음 노드로 만든다. 묶음인지는 플레이백 클래스로 안다.
	template <typename NodeType>
	static NodeType* CreateStateNode(UEdGraph& Graph, const FParsedState& State, int32 Index)
	{
		FGraphNodeCreator<NodeType> Creator(Graph);
		NodeType* StateNode = Creator.CreateNode(false);
		StateNode->NodePosX = Index * StateSpacingX;
		StateNode->NodePosY = 0;
		StateNode->StateName = State.Name;

		if (State.bHasPosition)
		{
			StateNode->NodePosX = State.PosX;
			StateNode->NodePosY = State.PosY;
		}

		if (State.bHasSize)
		{
			StateNode->NodeWidth = State.Width;
			StateNode->NodeHeight = State.Height;
		}

		if (State.Playback != nullptr)
		{
			StateNode->Playback = DuplicateObject<UYSAbilityPlaybackBase>(State.Playback, StateNode);
			StateNode->PlaybackClass = State.Playback->GetClass();
		}

		Creator.Finalize();
		return StateNode;
	}

	static void RebuildGraph(UYSPlaybackGraphAsset& Asset, const TArray<FParsedState>& States, const TArray<FParsedEntry>& Entries, const TArray<FParsedTransition>& Transitions)
	{
		UEdGraph& Graph = *Asset.EdGraph;
		Graph.Modify();

		TArray<UEdGraphNode*> NodesToRemove;
		UYSPlaybackGraphNode_Entry* EntryNode = nullptr;

		for (UEdGraphNode* Node : Graph.Nodes)
		{
			if (UYSPlaybackGraphNode_Entry* Entry = Cast<UYSPlaybackGraphNode_Entry>(Node))
			{
				EntryNode = Entry;
			}
			else if (Node != nullptr)
			{
				NodesToRemove.Add(Node);
			}
		}

		for (UEdGraphNode* Node : NodesToRemove)
		{
			Graph.RemoveNode(Node);
		}

		TArray<UYSPlaybackGraphNode_State*> StateNodes;

		for (int32 Index = 0; Index < States.Num(); ++Index)
		{
			const FParsedState& State = States[Index];

			if (State.Playback != nullptr && State.Playback->IsGroup())
			{
				StateNodes.Add(CreateStateNode<UYSPlaybackGraphNode_Group>(Graph, State, Index));
				continue;
			}

			StateNodes.Add(CreateStateNode<UYSPlaybackGraphNode_State>(Graph, State, Index));
		}

		TArray<UYSPlaybackGraphNode_GroupEntry*> EntryNodes;

		for (const FParsedEntry& Entry : Entries)
		{
			EntryNodes.Add(PlaceNode<UYSPlaybackGraphNode_GroupEntry>(Graph, Entry.PosX, Entry.PosY));
		}

		if (EntryNode != nullptr && EntryNode->GetOutputPin() != nullptr && StateNodes[0]->GetInputPin() != nullptr)
		{
			EntryNode->GetOutputPin()->BreakAllPinLinks();
			EntryNode->GetOutputPin()->MakeLinkTo(StateNodes[0]->GetInputPin());
		}

		// 종료 · 유지는 출발 상태마다 하나씩 돌려 쓴다 — 화살표마다 놓으면 노드가 불어나 안 읽힌다.
		TMap<int32, UYSPlaybackGraphNode_Base*> ExitNodes;
		TMap<int32, UYSPlaybackGraphNode_Base*> StayNodes;
		TMap<int32, int32> RouteCounts;

		for (const FParsedTransition& Transition : Transitions)
		{
			UYSPlaybackGraphNode_Base* FromNode = nullptr;
			int32 FromKey = Transition.From;

			// 묶음 입구는 상태 번호 뒤에 이어 센다. 화살표 자리를 나눠 쓰는 열쇠일 뿐이다.
			if (Transition.FromEntry != INDEX_NONE)
			{
				FromNode = EntryNodes[Transition.FromEntry];
				FromKey = States.Num() + Transition.FromEntry;
			}
			else
			{
				FromNode = StateNodes[Transition.From];
			}

			int32& RouteCount = RouteCounts.FindOrAdd(FromKey);

			FGraphNodeCreator<UYSPlaybackGraphNode_Transition> Creator(Graph);
			UYSPlaybackGraphNode_Transition* TransitionNode = Creator.CreateNode(false);
			TransitionNode->TaskIndex = Transition.TaskIndex;
			TransitionNode->OutputIndex = Transition.OutputIndex;
			TransitionNode->PriorityOrder = Transition.Priority;
			TransitionNode->TransitionConditions = Transition.Conditions;

			for (const UYSPlaybackAction* Action : Transition.Actions)
			{
				if (Action != nullptr)
				{
					TransitionNode->Actions.Add(DuplicateObject<UYSPlaybackAction>(Action, TransitionNode));
				}
			}

			TransitionNode->NodePosX = Transition.bHasPosition ? Transition.PosX : FromNode->NodePosX + StateSpacingX / 2;
			TransitionNode->NodePosY = Transition.bHasPosition ? Transition.PosY : 180 + RouteCount * 90;
			Creator.Finalize();
			++RouteCount;

			UYSPlaybackGraphNode_Base* TargetNode = nullptr;

			if (StateNodes.IsValidIndex(Transition.To))
			{
				TargetNode = StateNodes[Transition.To];
			}
			else if (Transition.bStay)
			{
				UYSPlaybackGraphNode_Base*& Stay = StayNodes.FindOrAdd(Transition.From);
				const FIntPoint Position = States[Transition.From].StayPosition.Get(FIntPoint(FromNode->NodePosX + 120, FromNode->NodePosY - 220));
				Stay = Stay != nullptr ? Stay : PlaceNode<UYSPlaybackGraphNode_Stay>(Graph, Position.X, Position.Y);
				TargetNode = Stay;
			}
			else
			{
				UYSPlaybackGraphNode_Base*& Exit = ExitNodes.FindOrAdd(Transition.From);
				const FIntPoint Position = States[Transition.From].ExitPosition.Get(FIntPoint(FromNode->NodePosX + 120, FromNode->NodePosY + 320));
				Exit = Exit != nullptr ? Exit : PlaceNode<UYSPlaybackGraphNode_Exit>(Graph, Position.X, Position.Y);
				TargetNode = Exit;
			}

			TransitionNode->CreateConnections(FromNode, TargetNode);
		}

		Graph.NotifyGraphChanged();
		FYSPlaybackGraphCompiler::Compile(&Asset);
	}

	static FString SaveBackup(const UYSPlaybackGraphAsset& Asset, FContext& Context)
	{
		FContext BackupContext;
		const FString Text = ToJsonString(ExportGraph(Asset, BackupContext), true);
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("PlaybackGraphBackup") /
			FString::Printf(TEXT("%s_%s.json"), *Asset.GetName(), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))));

		if (BackupContext.Errors.Num() > 0 || FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) == false)
		{
			Context.Errors.Add(FString::Printf(TEXT("백업을 쓰지 못해 그래프를 바꾸지 않았다 : %s"), *Path));
			return FString();
		}

		return Path;
	}

	static FString Finish(const TSharedRef<FJsonObject>& Result, const FContext& Context)
	{
		Result->SetBoolField(TEXT("ok"), Context.Errors.Num() == 0);
		Result->SetArrayField(TEXT("errors"), ToJsonStrings(Context.Errors));
		Result->SetArrayField(TEXT("warnings"), ToJsonStrings(Context.Warnings));
		return ToJsonString(Result, false);
	}
}

FString UYSPlaybackGraphScript::ExportGraphJson(UYSPlaybackGraphAsset* Asset)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;

	if (IsValid(Asset) == false)
	{
		Context.Errors.Add(TEXT("그래프 애셋이 아니다"));
		return Finish(MakeShared<FJsonObject>(), Context);
	}

	TSharedRef<FJsonObject> Root = ExportGraph(*Asset, Context);

	if (Context.Warnings.Num() > 0)
	{
		Root->SetArrayField(TEXT("warnings"), ToJsonStrings(Context.Warnings));
	}

	return ToJsonString(Root, true);
}

FString UYSPlaybackGraphScript::ApplyGraphJson(UYSPlaybackGraphAsset* Asset, const FString& Json)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();

	if (IsValid(Asset) == false || Asset->EdGraph == nullptr)
	{
		Context.Errors.Add(TEXT("그래프가 있는 그래프 애셋이 아니다"));
		return Finish(Result, Context);
	}

	TSharedPtr<FJsonObject> Root;

	if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) == false || Root.IsValid() == false)
	{
		Context.Errors.Add(TEXT("JSON 을 읽지 못했다"));
		return Finish(Result, Context);
	}

	TArray<FParsedState> States;
	TArray<FParsedEntry> Entries;
	TArray<FParsedTransition> Transitions;
	ParseGraph(*Root, States, Entries, Transitions, Context);

	if (Context.Errors.Num() > 0)
	{
		Result->SetStringField(TEXT("note"), TEXT("오류가 있어 그래프를 바꾸지 않았다"));
		return Finish(Result, Context);
	}

	const FString BackupPath = SaveBackup(*Asset, Context);

	if (Context.Errors.Num() > 0)
	{
		return Finish(Result, Context);
	}

	{
		const FScopedTransaction Transaction(LOCTEXT("ApplyGraphJson", "JSON 으로 플레이백 그래프 다시 쓰기"));
		Asset->Modify();
		RebuildGraph(*Asset, States, Entries, Transitions);
	}

	Result->SetStringField(TEXT("backup"), BackupPath);
	WriteCompileResult(*Asset, *Result);
	return Finish(Result, Context);
}

FString UYSPlaybackGraphScript::GetCompileResult(UYSPlaybackGraphAsset* Asset)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();

	if (IsValid(Asset) == false)
	{
		Context.Errors.Add(TEXT("그래프 애셋이 아니다"));
		return Finish(Result, Context);
	}

	WriteCompileResult(*Asset, *Result);
	return Finish(Result, Context);
}

FString UYSPlaybackGraphScript::CompileGraph(UYSPlaybackGraphAsset* Asset)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();

	if (IsValid(Asset) == false || Asset->EdGraph == nullptr)
	{
		Context.Errors.Add(TEXT("그래프가 있는 그래프 애셋이 아니다"));
		return Finish(Result, Context);
	}

	FYSPlaybackGraphCompiler::Compile(Asset);

	WriteCompileResult(*Asset, *Result);
	return Finish(Result, Context);
}

namespace YSPlaybackGraphView
{
	static TSharedPtr<SGraphEditor> FindGraphEditor(UYSPlaybackGraphAsset& Asset)
	{
		if (GEditor == nullptr)
		{
			return nullptr;
		}

		UAssetEditorSubsystem* Subsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();

		if (Subsystem == nullptr)
		{
			return nullptr;
		}

		IAssetEditorInstance* Instance = Subsystem->FindEditorForAsset(&Asset, false);

		if (Instance == nullptr || Instance->GetEditorName() != FYSPlaybackGraphEditor::ToolkitName)
		{
			return nullptr;
		}

		return static_cast<FYSPlaybackGraphEditor*>(Instance)->GetGraphEditor();
	}
}

FString UYSPlaybackGraphScript::FocusGraph(UYSPlaybackGraphAsset* Asset)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();

	if (IsValid(Asset) == false || GEditor == nullptr)
	{
		Context.Errors.Add(TEXT("그래프 애셋이 아니거나 에디터가 없다"));
		return Finish(Result, Context);
	}

	// 막 연 에디터는 패널 크기가 아직 없어 맞춤이 빠진다.
	if (YSPlaybackGraphView::FindGraphEditor(*Asset).IsValid() == false)
	{
		Context.Warnings.Add(TEXT("에디터를 막 열었다. 맞춤이 빠질 수 있으니 한 번 더 부른다"));
	}

	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Asset);

	const TSharedPtr<SGraphEditor> GraphEditor = YSPlaybackGraphView::FindGraphEditor(*Asset);

	if (GraphEditor.IsValid() == false)
	{
		Context.Errors.Add(TEXT("그래프 에디터를 찾지 못했다"));
		return Finish(Result, Context);
	}

	GraphEditor->ZoomToFit(false);
	return Finish(Result, Context);
}

FString UYSPlaybackGraphScript::CaptureGraph(UYSPlaybackGraphAsset* Asset, const FString& FilePath)
{
	using namespace YSPlaybackGraphJson;

	FContext Context;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();

	if (IsValid(Asset) == false || FilePath.IsEmpty())
	{
		Context.Errors.Add(TEXT("그래프 애셋과 저장 경로가 있어야 한다"));
		return Finish(Result, Context);
	}

	const TSharedPtr<SGraphEditor> GraphEditor = YSPlaybackGraphView::FindGraphEditor(*Asset);

	if (GraphEditor.IsValid() == false)
	{
		Context.Errors.Add(TEXT("열린 그래프 에디터가 없다. FocusGraph 를 먼저 부른다"));
		return Finish(Result, Context);
	}

	TArray<FColor> Pixels;
	FIntVector Size;

	if (FSlateApplication::Get().TakeScreenshot(GraphEditor.ToSharedRef(), Pixels, Size) == false)
	{
		Context.Errors.Add(TEXT("그래프 패널을 찍지 못했다. 탭이 가려져 있으면 FocusGraph 를 다시 부른다"));
		return Finish(Result, Context);
	}

	// 창 버퍼의 알파는 0 일 수 있어 그대로 저장하면 투명한 그림이 된다.
	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}

	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);

	if (FFileHelper::SaveArrayToFile(Png, *FilePath) == false)
	{
		Context.Errors.Add(FString::Printf(TEXT("%s 에 저장하지 못했다"), *FilePath));
		return Finish(Result, Context);
	}

	Result->SetStringField(TEXT("path"), FilePath);
	Result->SetNumberField(TEXT("width"), Size.X);
	Result->SetNumberField(TEXT("height"), Size.Y);
	return Finish(Result, Context);
}

#undef LOCTEXT_NAMESPACE
