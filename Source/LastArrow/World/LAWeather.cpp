#include "World/LAWeather.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LAGameState.h"
#include "LastArrow.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"

ALAWeather::ALAWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;   // jeder Rechner liest das Wetter aus dem GameState
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALAWeather::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		Sun = *It;
		BaseIntensity = It->GetLightComponent()->Intensity;
		BaseColor = It->GetLightComponent()->GetLightColor();
		BaseRotation = It->GetActorRotation();
		bFoundSun = true;
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		Fog = *It;
		BaseFogDensity = It->GetComponent()->FogDensity;
		BaseFogColor = It->GetComponent()->FogInscatteringLuminance;
		bFoundFog = true;
		break;
	}
	UE_LOG(LogLastArrow, Log, TEXT("Wetter: Sonne gefunden %d (Mobilität %d), Nebel gefunden %d"), bFoundSun ? 1 : 0, Sun ? int32(Sun->GetRootComponent()->Mobility.GetValue()) : -1, bFoundFog ? 1 : 0);
	// Sonne und Nebel müssen sich zur Laufzeit ändern dürfen
	if (Sun && Sun->GetRootComponent())
	{
		Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	}
	if (UStaticMesh* Curtain = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/World/SM_LARainCurtain.SM_LARainCurtain"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		RainCurtain = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		RainCurtain->SetStaticMesh(Curtain);
		RainCurtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RainCurtain->SetCanEverAffectNavigation(false);
		RainCurtain->SetCastShadow(false);
		RainCurtain->SetupAttachment(GetRootComponent());
		RainCurtain->SetVisibility(false);
		RainCurtain->RegisterComponent();
		RainMaterial = RainCurtain->CreateDynamicMaterialInstance(0);
	}
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("LAWeather="), ForcedWeather);
#endif
}

void ALAWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	ELAWeather Weather = State ? State->GetWeather() : ELAWeather::Clear;
	if (ForcedWeather >= 0 && ForcedWeather < int32(ELAWeather::Count))
	{
		Weather = ELAWeather(ForcedWeather);
	}
	const LAWeatherMath::FLook Target = LAWeatherMath::ApplyArea(LAWeatherMath::LookOf(Weather), State ? State->GetArea() : ELAArea::Forest);
	const float Speed = DeltaSeconds * 0.45f;   // etwa 2 Sekunden Überblendung
	Current.LightScale = FMath::FInterpConstantTo(Current.LightScale, Target.LightScale, Speed, 1.f);
	Current.FogScale = FMath::FInterpConstantTo(Current.FogScale, Target.FogScale, Speed * 30.f, 1.f);
	Current.Rain = FMath::FInterpConstantTo(Current.Rain, Target.Rain, Speed, 1.f);
	Current.SunPitchBlend = FMath::FInterpConstantTo(Current.SunPitchBlend, Target.SunPitchBlend, Speed, 1.f);
	Current.WarmBlend = FMath::FInterpConstantTo(Current.WarmBlend, Target.WarmBlend, Speed, 1.f);
	Current.GrayBlend = FMath::FInterpConstantTo(Current.GrayBlend, Target.GrayBlend, Speed, 1.f);
	Current.GreenBlend = FMath::FInterpConstantTo(Current.GreenBlend, Target.GreenBlend, Speed, 1.f);

	if (bFoundSun && Sun)
	{
		ULightComponent* Light = Sun->GetLightComponent();
		FLinearColor Color = FLinearColor::LerpUsingHSV(BaseColor, FLinearColor(0.62f, 0.7f, 0.82f), Current.GrayBlend);
		Color = FLinearColor::LerpUsingHSV(Color, FLinearColor(1.f, 0.52f, 0.28f), Current.WarmBlend);
		Color = FLinearColor::LerpUsingHSV(Color, FLinearColor(0.72f, 0.85f, 0.5f), Current.GreenBlend);
		Light->SetLightColor(Color);
		Light->SetIntensity(BaseIntensity * Current.LightScale);
		FRotator Rotation = BaseRotation;
		Rotation.Pitch = FMath::Lerp(BaseRotation.Pitch, -9.f, Current.SunPitchBlend);
		Sun->SetActorRotation(Rotation);
	}
	if (bFoundFog && Fog)
	{
		UExponentialHeightFogComponent* Component = Fog->GetComponent();
		Component->SetFogDensity(BaseFogDensity * Current.FogScale);
		FLinearColor FogColor = FLinearColor::LerpUsingHSV(BaseFogColor, FLinearColor(0.55f, 0.6f, 0.66f), FMath::Max(Current.GrayBlend, FMath::Clamp((Current.FogScale - 1.f) / 20.f, 0.f, 1.f)));
		FogColor = FLinearColor::LerpUsingHSV(FogColor, FLinearColor(0.9f, 0.45f, 0.25f), Current.WarmBlend);
		FogColor = FLinearColor::LerpUsingHSV(FogColor, FLinearColor(0.3f, 0.4f, 0.28f), Current.GreenBlend);
		Component->SetFogInscatteringColor(FogColor);
	}
	if (RainCurtain)
	{
		RainCurtain->SetVisibility(Current.Rain > 0.01f);
		if (RainMaterial)
		{
			RainMaterial->SetScalarParameterValue(TEXT("Intensity"), Current.Rain);
		}
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				RainCurtain->SetWorldLocation(Pawn->GetActorLocation());
			}
		}
	}
}
