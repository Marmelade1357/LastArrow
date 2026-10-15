#include "LABuildStateTreeCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StateTreeAIComponentSchema.h"
#include "Components/StateTreeComponentSchema.h"
#include "Data/LADuckTypeData.h"

#include "Enemies/LADuckAIController.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/StateTree/LADuckConditions.h"
#include "Enemies/StateTree/LADuckTasks.h"
#include "Misc/PackageName.h"
#include "StateTree.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeEditingSubsystem.h"
#include "StateTreeEditorData.h"
#include "StateTreeEditorModule.h"
#include "StateTreeEditorSchema.h"
#include "StateTreeState.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogLAEditor, Log, All);

namespace
{
	const TCHAR* TreePackage = TEXT("/Game/LastArrow/AI/ST_Duck");
	const TCHAR* DuckPackages[] = {
		TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Standard"),
		TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Tank"),
		TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Speed"),
		TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Berserker"),
	};

	bool SaveAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	template <typename T>
	T* PropertyPtr(UObject* Object, FName Name)
	{
		FProperty* Property = Object->GetClass()->FindPropertyByName(Name);
		return Property ? Property->ContainerPtrToValuePtr<T>(Object) : nullptr;
	}

	/** Schema "StateTree AI Component" mit unserer Ente und unserem Controller als Kontext. */
	UStateTreeSchema* MakeSchema(UObject* Outer)
	{
		UStateTreeSchema* Schema = NewObject<UStateTreeSchema>(Outer, UStateTreeAIComponentSchema::StaticClass(), FName(), RF_Transactional);

		// ContextActorClass und AIControllerClass sind geschützt; im Editor hält PostEditChange die Kontext-Beschreibungen
		// synchron, hier setzen wir beides von Hand.
		auto* ActorClass = PropertyPtr<TSubclassOf<AActor>>(Schema, TEXT("ContextActorClass"));
		auto* ControllerClass = PropertyPtr<TSubclassOf<AAIController>>(Schema, TEXT("AIControllerClass"));
		auto* Descs = PropertyPtr<TArray<FStateTreeExternalDataDesc>>(Schema, TEXT("ContextDataDescs"));
		if (!ActorClass || !ControllerClass || !Descs || Descs->Num() < 2)
		{
			UE_LOG(LogLAEditor, Error, TEXT("Schema-Properties nicht gefunden"));
			return nullptr;
		}
		*ActorClass = ALADuckBase::StaticClass();
		*ControllerClass = ALADuckAIController::StaticClass();
		(*Descs)[0].Struct = ALADuckBase::StaticClass();
		(*Descs)[1].Struct = ALADuckAIController::StaticClass();
		return Schema;
	}
}

int32 ULABuildStateTreeCommandlet::Main(const FString& Params)
{
	UPackage* Package = CreatePackage(TreePackage);
	UStateTree* Tree = FindObject<UStateTree>(Package, TEXT("ST_Duck"));
	if (!Tree)
	{
		Tree = LoadObject<UStateTree>(nullptr, *(FString(TreePackage) + TEXT(".ST_Duck")), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	if (!Tree)
	{
		Tree = NewObject<UStateTree>(Package, TEXT("ST_Duck"), RF_Public | RF_Standalone | RF_Transactional);
	}

	// Frische Editor-Daten, damit ein erneuter Lauf den Baum sauber neu aufbaut
	TNonNullSubclassOf<UStateTreeEditorData> EditorDataClass = FStateTreeEditorModule::GetModule().GetEditorDataClass(UStateTreeAIComponentSchema::StaticClass());
	UStateTreeEditorData* EditorData = NewObject<UStateTreeEditorData>(Tree, EditorDataClass, FName(), RF_Transactional);
	Tree->EditorData = EditorData;
	EditorData->Schema = MakeSchema(EditorData);
	if (!EditorData->Schema)
	{
		return 1;
	}
	TNonNullSubclassOf<UStateTreeEditorSchema> EditorSchemaClass = FStateTreeEditorModule::GetModule().GetEditorSchemaClass(UStateTreeAIComponentSchema::StaticClass());
	EditorData->EditorSchema = NewObject<UStateTreeEditorSchema>(EditorData, EditorSchemaClass, FName(), RF_Transactional);

	// Root wählt das erste Kind, dessen Enter Condition passt; endet ein Abschnitt, wird neu gewählt (Architektur 6.1)
	UStateTreeState& Root = EditorData->AddRootState();
	Root.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, &Root);

	UStateTreeState& Escape = Root.AddChildState(TEXT("Escape"));
	Escape.AddEnterCondition<FLACondition_HasLooted>();
	Escape.AddTask<FLATask_Escape>();

	UStateTreeState& StealGold = Root.AddChildState(TEXT("StealGold"));
	StealGold.AddEnterCondition<FLACondition_IsInLootZone>();
	StealGold.AddTask<FLATask_StealGold>();

	UStateTreeState& PushToVault = Root.AddChildState(TEXT("PushToVault"));
	PushToVault.AddEnterCondition<FLACondition_IsAtLaneEnd>();
	PushToVault.AddTask<FLATask_PushToVault>();

	UStateTreeState& AttackStructure = Root.AddChildState(TEXT("AttackStructure"));
	AttackStructure.AddEnterCondition<FLACondition_IsBlockedByStructure>();
	AttackStructure.AddTask<FLATask_AttackStructure>();

	UStateTreeState& FollowLane = Root.AddChildState(TEXT("FollowLane"));
	FollowLane.AddTask<FLATask_FollowLane>();

	FStateTreeCompilerLog Log;
	const bool bCompiled = UStateTreeEditingSubsystem::CompileStateTree(Tree, Log);
	Log.DumpToLog(LogLAEditor);
	if (!bCompiled)
	{
		UE_LOG(LogLAEditor, Error, TEXT("ST_Duck lässt sich nicht kompilieren"));
		return 2;
	}

	FAssetRegistryModule::AssetCreated(Tree);
	if (!SaveAsset(Tree))
	{
		UE_LOG(LogLAEditor, Error, TEXT("ST_Duck konnte nicht gespeichert werden"));
		return 3;
	}
	UE_LOG(LogLAEditor, Display, TEXT("ST_Duck kompiliert und gespeichert"));

	for (const TCHAR* PackageName : DuckPackages)
	{
		ULADuckTypeData* Data = LoadObject<ULADuckTypeData>(nullptr, *(FString(PackageName) + TEXT(".") + FPackageName::GetShortName(PackageName)));
		if (!Data)
		{
			UE_LOG(LogLAEditor, Error, TEXT("%s nicht gefunden"), PackageName);
			return 4;
		}
		Data->StateTree = Tree;
		if (!SaveAsset(Data))
		{
			UE_LOG(LogLAEditor, Error, TEXT("%s konnte nicht gespeichert werden"), PackageName);
			return 5;
		}
		UE_LOG(LogLAEditor, Display, TEXT("%s: StateTree eingetragen"), PackageName);
	}
	return 0;
}
