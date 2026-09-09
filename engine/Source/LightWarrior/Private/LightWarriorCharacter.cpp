#include "LightWarriorCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorAudio.h"
#include "LightWarriorPersistenceSubsystem.h"
#include "LightWarriorShellSubsystem.h"
#include "LightWarriorVfx.h"
#include "NavigationInvokerComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SacredCircle.h"
#include "ShadowEnemy.h"

ALightWarriorCharacter::ALightWarriorCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    // The arena map has authored geometry near the spawn pad; never fail the
    // player spawn over a solvable overlap.
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    // Enemies path on invoker-generated navmesh; the chase target must also
    // keep tiles generated around itself.
    NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
    NavInvoker->SetGenerationRadii(3000.0f, 3600.0f);

    static ConstructorHelpers::FObjectFinder<UInputMappingContext> MappingContextAsset(TEXT("/Game/LightWarrior/Input/IMC_LightWarrior.IMC_LightWarrior"));
    static ConstructorHelpers::FObjectFinder<UInputAction> MoveActionAsset(TEXT("/Game/LightWarrior/Input/IA_Move.IA_Move"));
    static ConstructorHelpers::FObjectFinder<UInputAction> LookActionAsset(TEXT("/Game/LightWarrior/Input/IA_Look.IA_Look"));
    static ConstructorHelpers::FObjectFinder<UInputAction> DashActionAsset(TEXT("/Game/LightWarrior/Input/IA_Dash.IA_Dash"));
    static ConstructorHelpers::FObjectFinder<UInputAction> StrikeActionAsset(TEXT("/Game/LightWarrior/Input/IA_LightStrike.IA_LightStrike"));
    static ConstructorHelpers::FObjectFinder<UInputAction> PauseActionAsset(TEXT("/Game/LightWarrior/Input/IA_Pause.IA_Pause"));
    DefaultMappingContext = MappingContextAsset.Object;
    MoveAction = MoveActionAsset.Object;
    LookAction = LookActionAsset.Object;
    DashAction = DashActionAsset.Object;
    StrikeAction = StrikeActionAsset.Object;
    PauseAction = PauseActionAsset.Object;

    // Skeletal hero from the animation pipeline. Scale 1.0, faces +Y at yaw 0,
    // so the mesh sits at the capsule base with the mannequin-style -90 yaw.
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> HeroSkeletalAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/SK_LW_Hero.SK_LW_Hero"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeroIdleAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/A_LW_Hero_Idle.A_LW_Hero_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeroRunAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/A_LW_Hero_Run.A_LW_Hero_Run"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeroAttackAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/A_LW_Hero_Attack.A_LW_Hero_Attack"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeroDeathAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/A_LW_Hero_Death.A_LW_Hero_Death"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeroDashAsset(TEXT("/Game/LightWarrior/CharactersKnight/Hero/A_LW_Hero_Dash.A_LW_Hero_Dash"));
    if (HeroSkeletalAsset.Succeeded() && GetMesh())
    {
        bUsingSkeletalHero = true;
        GetMesh()->SetSkeletalMesh(HeroSkeletalAsset.Object);
        GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
        GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        HeroIdleAnim = HeroIdleAsset.Object;
        HeroRunAnim = HeroRunAsset.Object;
        HeroAttackAnim = HeroAttackAsset.Object;
        HeroDeathAnim = HeroDeathAsset.Object;
        HeroDashAnim = HeroDashAsset.Object;
    }

    // Set up the attachment only after the skeleton exists: setting absolute
    // scale evaluates the socket transform even before component registration.
    ForgedWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ForgedWeaponMesh"));
    ForgedWeaponMesh->SetupAttachment(GetMesh(), TEXT("hand_r"));
    // The existing FBX skeleton carries a 100x unit scale on its bones. Static
    // weapons are already in centimetres: inherit the hand's pose, not its scale.
    ForgedWeaponMesh->SetAbsolute(false, false, true);
    ForgedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ForgedWeaponMesh->SetCanEverAffectNavigation(false);
    ForgedSwordAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/ForgedV1/SM_LW_ForgedSword.SM_LW_ForgedSword"));
    ForgedHammerAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/ForgedV1/SM_LW_ForgedHammer.SM_LW_ForgedHammer"));
    ForgedWeaponMesh->SetStaticMesh(ForgedSwordAsset);
    ForgedWeaponMesh->SetRelativeLocation(FVector::ZeroVector);
    ForgedWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.0f, 900.0f, 0.0f);
    GetCharacterMovement()->MaxWalkSpeed = 600.0f;
    GetCharacterMovement()->MaxAcceleration = 4200.0f;
    GetCharacterMovement()->BrakingDecelerationWalking = NormalBrakingDeceleration;
    GetCharacterMovement()->GroundFriction = NormalGroundFriction;
    GetCharacterMovement()->BrakingFrictionFactor = 1.0f;

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    // Movement is camera-relative, so the camera must not inherit the body's
    // orient-to-movement or strike-assist turns (that feedback caused spirals).
    CameraBoom->SetUsingAbsoluteRotation(true);
    CameraBoom->TargetArmLength = 620.0f;
    CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 35.0f);
    CameraBoom->TargetOffset = FVector(0.0f, 0.0f, 20.0f);
    CameraBoom->SetRelativeRotation(FRotator(-30.0f, 0.0f, 0.0f));
    CameraBoom->bUsePawnControlRotation = false;
    CameraBoom->bDoCollisionTest = false;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 13.0f;
    CameraBoom->CameraLagMaxDistance = 95.0f;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
    FollowCamera->SetFieldOfView(68.0f);

    HeroMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroMesh"));
    HeroMesh->SetupAttachment(RootComponent);
    HeroMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -18.0f));
    HeroMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 1.65f));
    HeroMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroMesh->SetHiddenInGame(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> GeneratedHeroAsset(TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Torso.SM_LW_Torso"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HeroMeshAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HeroSphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HeroCubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (GeneratedHeroAsset.Succeeded())
    {
        bUsingGeneratedHeroMesh = true;
        HeroMesh->SetStaticMesh(GeneratedHeroAsset.Object);
        HeroMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroMeshAsset.Succeeded())
    {
        HeroMesh->SetStaticMesh(HeroMeshAsset.Object);
    }

    HeroHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroHeadMesh"));
    HeroHeadMesh->SetupAttachment(RootComponent);
    HeroHeadMesh->SetRelativeLocation(FVector(30.0f, 0.0f, 122.0f));
    HeroHeadMesh->SetRelativeScale3D(FVector(0.82f, 0.82f, 0.82f));
    HeroHeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroHeadMesh->SetHiddenInGame(false);
    if (UStaticMesh* GeneratedHeadMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Head.SM_LW_Head")))
    {
        HeroHeadMesh->SetStaticMesh(GeneratedHeadMesh);
        HeroHeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroHeadMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroHeadMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroSphereAsset.Succeeded())
    {
        HeroHeadMesh->SetStaticMesh(HeroSphereAsset.Object);
    }

    HeroLeftEyeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroLeftEyeMesh"));
    HeroLeftEyeMesh->SetupAttachment(RootComponent);
    HeroLeftEyeMesh->SetRelativeLocation(FVector(103.0f, -20.0f, 136.0f));
    HeroLeftEyeMesh->SetRelativeScale3D(FVector(0.12f, 0.08f, 0.12f));
    HeroLeftEyeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* GeneratedEyeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Eye_L.SM_LW_Eye_L")))
    {
        HeroLeftEyeMesh->SetStaticMesh(GeneratedEyeMesh);
        HeroLeftEyeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroLeftEyeMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroLeftEyeMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroSphereAsset.Succeeded())
    {
        HeroLeftEyeMesh->SetStaticMesh(HeroSphereAsset.Object);
    }

    HeroRightEyeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroRightEyeMesh"));
    HeroRightEyeMesh->SetupAttachment(RootComponent);
    HeroRightEyeMesh->SetRelativeLocation(FVector(103.0f, 20.0f, 136.0f));
    HeroRightEyeMesh->SetRelativeScale3D(FVector(0.12f, 0.08f, 0.12f));
    HeroRightEyeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* GeneratedEyeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Eye_R.SM_LW_Eye_R")))
    {
        HeroRightEyeMesh->SetStaticMesh(GeneratedEyeMesh);
        HeroRightEyeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroRightEyeMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroRightEyeMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroSphereAsset.Succeeded())
    {
        HeroRightEyeMesh->SetStaticMesh(HeroSphereAsset.Object);
    }

    HeroLeftArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroLeftArmMesh"));
    HeroLeftArmMesh->SetupAttachment(RootComponent);
    HeroLeftArmMesh->SetRelativeLocation(FVector(14.0f, -74.0f, 44.0f));
    HeroLeftArmMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -28.0f));
    HeroLeftArmMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 1.22f));
    HeroLeftArmMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* GeneratedArmMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_UpperArm_L.SM_LW_UpperArm_L")))
    {
        HeroLeftArmMesh->SetStaticMesh(GeneratedArmMesh);
        HeroLeftArmMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroLeftArmMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroLeftArmMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroMeshAsset.Succeeded())
    {
        HeroLeftArmMesh->SetStaticMesh(HeroMeshAsset.Object);
    }

    HeroRightArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroRightArmMesh"));
    HeroRightArmMesh->SetupAttachment(RootComponent);
    HeroRightArmMesh->SetRelativeLocation(FVector(18.0f, 82.0f, 50.0f));
    HeroRightArmMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 24.0f));
    HeroRightArmMesh->SetRelativeScale3D(FVector(0.26f, 0.26f, 1.32f));
    HeroRightArmMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* GeneratedArmMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_UpperArm_R.SM_LW_UpperArm_R")))
    {
        HeroRightArmMesh->SetStaticMesh(GeneratedArmMesh);
        HeroRightArmMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroRightArmMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroRightArmMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
    }
    else if (HeroMeshAsset.Succeeded())
    {
        HeroRightArmMesh->SetStaticMesh(HeroMeshAsset.Object);
    }

    auto AddGeneratedHeroDetail = [this](const TCHAR* ComponentName, const TCHAR* AssetPath, const FLinearColor& Tint)
    {
        UStaticMeshComponent* DetailMesh = CreateDefaultSubobject<UStaticMeshComponent>(ComponentName);
        DetailMesh->SetupAttachment(RootComponent);
        DetailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        DetailMesh->SetCastShadow(false);
        DetailMesh->SetHiddenInGame(true);
        if (UStaticMesh* GeneratedMesh = LoadObject<UStaticMesh>(nullptr, AssetPath))
        {
            DetailMesh->SetStaticMesh(GeneratedMesh);
            DetailMesh->SetHiddenInGame(false);
            DetailMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
            DetailMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            DetailMesh->SetRelativeScale3D(FVector(64.0f, 64.0f, 64.0f));
        }
        HeroDetailMeshes.Add(DetailMesh);
        HeroDetailColors.Add(Tint);
        return DetailMesh;
    };

    AddGeneratedHeroDetail(TEXT("HeroChestPlateMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_ChestPlate.SM_LW_ChestPlate"), FLinearColor(0.18f, 0.40f, 0.58f));
    AddGeneratedHeroDetail(TEXT("HeroChestEmblemMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_ChestEmblem.SM_LW_ChestEmblem"), FLinearColor(1.0f, 0.84f, 0.24f));
    AddGeneratedHeroDetail(TEXT("HeroHelmetMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Helmet.SM_LW_Helmet"), FLinearColor(0.16f, 0.34f, 0.52f));
    AddGeneratedHeroDetail(TEXT("HeroHelmetCrestMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_HelmetCrest.SM_LW_HelmetCrest"), FLinearColor(0.95f, 0.76f, 0.18f));
    AddGeneratedHeroDetail(TEXT("HeroCrownBandMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_CrownBand.SM_LW_CrownBand"), FLinearColor(1.0f, 0.82f, 0.22f));
    AddGeneratedHeroDetail(TEXT("HeroBeltMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Belt.SM_LW_Belt"), FLinearColor(0.95f, 0.70f, 0.22f));
    AddGeneratedHeroDetail(TEXT("HeroLeftPauldronMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Pauldron_L.SM_LW_Pauldron_L"), FLinearColor(0.16f, 0.38f, 0.58f));
    AddGeneratedHeroDetail(TEXT("HeroRightPauldronMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Pauldron_R.SM_LW_Pauldron_R"), FLinearColor(0.16f, 0.38f, 0.58f));
    AddGeneratedHeroDetail(TEXT("HeroLeftBracerMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Bracer_L.SM_LW_Bracer_L"), FLinearColor(0.18f, 0.35f, 0.50f));
    AddGeneratedHeroDetail(TEXT("HeroRightBracerMesh"), TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Bracer_R.SM_LW_Bracer_R"), FLinearColor(0.18f, 0.35f, 0.50f));

    HeroCapeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroCapeMesh"));
    HeroCapeMesh->SetupAttachment(RootComponent);
    HeroCapeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroCapeMesh->SetCastShadow(false);
    HeroCapeMesh->SetHiddenInGame(true);
    if (UStaticMesh* GeneratedCapeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_Cape.SM_LW_Cape")))
    {
        HeroCapeMesh->SetStaticMesh(GeneratedCapeMesh);
        HeroCapeMesh->SetHiddenInGame(false);
        HeroCapeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroCapeMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroCapeMesh->SetRelativeScale3D(FVector(74.0f, 74.0f, 74.0f));
    }

    HeroBackHaloMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroBackHaloMesh"));
    HeroBackHaloMesh->SetupAttachment(RootComponent);
    HeroBackHaloMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroBackHaloMesh->SetCastShadow(false);
    HeroBackHaloMesh->SetHiddenInGame(true);
    if (UStaticMesh* GeneratedBackHaloMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Characters/SM_LW_BackSacredCircle.SM_LW_BackSacredCircle")))
    {
        HeroBackHaloMesh->SetStaticMesh(GeneratedBackHaloMesh);
        HeroBackHaloMesh->SetHiddenInGame(false);
        HeroBackHaloMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
        HeroBackHaloMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
        HeroBackHaloMesh->SetRelativeScale3D(FVector(78.0f, 78.0f, 78.0f));
    }

    HeroHammerHandleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroHammerHandleMesh"));
    HeroHammerHandleMesh->SetupAttachment(RootComponent);
    HeroHammerHandleMesh->SetRelativeLocation(FVector(34.0f, 58.0f, 82.0f));
    HeroHammerHandleMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -16.0f));
    HeroHammerHandleMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 1.34f));
    HeroHammerHandleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* GeneratedGripMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Weapons/SM_LW_ThunderHammer_Grip.SM_LW_ThunderHammer_Grip")))
    {
        bUsingGeneratedHammerMesh = true;
        HeroHammerHandleMesh->SetStaticMesh(GeneratedGripMesh);
        HeroHammerHandleMesh->SetHiddenInGame(true);
        HeroHammerHandleMesh->SetRelativeLocation(FVector(42.0f, 68.0f, 128.0f));
        HeroHammerHandleMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -18.0f));
        HeroHammerHandleMesh->SetRelativeScale3D(FVector(4.0f, 4.0f, 4.0f));
    }
    else if (HeroMeshAsset.Succeeded())
    {
        HeroHammerHandleMesh->SetStaticMesh(HeroMeshAsset.Object);
    }

    HeroHammerHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroHammerHeadMesh"));
    HeroHammerHeadMesh->SetupAttachment(RootComponent);
    HeroHammerHeadMesh->SetRelativeLocation(FVector(92.0f, 148.0f, 158.0f));
    HeroHammerHeadMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -16.0f));
    HeroHammerHeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    if (UStaticMesh* GeneratedHammerHeadMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Weapons/SM_LW_ThunderHammer_Head.SM_LW_ThunderHammer_Head")))
    {
        bUsingGeneratedHammerMesh = true;
        HeroHammerHeadMesh->SetStaticMesh(GeneratedHammerHeadMesh);
        HeroHammerHeadMesh->SetHiddenInGame(true);
        HeroHammerHeadMesh->SetRelativeLocation(FVector(42.0f, 80.0f, 146.0f));
        HeroHammerHeadMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -18.0f));
        HeroHammerHeadMesh->SetRelativeScale3D(FVector(18.0f, 18.0f, 18.0f));
    }
    else if (HeroCubeAsset.Succeeded())
    {
        bUsingGeneratedHammerMesh = false;
        HeroHammerHeadMesh->SetStaticMesh(HeroCubeAsset.Object);
        HeroHammerHeadMesh->SetRelativeLocation(FVector(42.0f, 68.0f, 128.0f));
        HeroHammerHeadMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -18.0f));
        HeroHammerHeadMesh->SetRelativeScale3D(FVector(0.74f, 0.32f, 0.32f));
    }

    HeroHammerCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroHammerCoreMesh"));
    HeroHammerCoreMesh->SetupAttachment(RootComponent);
    HeroHammerCoreMesh->SetRelativeLocation(FVector(42.0f, 80.0f, 146.0f));
    HeroHammerCoreMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -18.0f));
    HeroHammerCoreMesh->SetRelativeScale3D(FVector(20.0f, 20.0f, 20.0f));
    HeroHammerCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroHammerCoreMesh->SetCastShadow(false);
    if (UStaticMesh* GeneratedHammerCoreMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Pickups/SM_LW_LightShard.SM_LW_LightShard")))
    {
        bUsingGeneratedHammerMesh = true;
        HeroHammerCoreMesh->SetStaticMesh(GeneratedHammerCoreMesh);
    }
    else
    {
        HeroHammerCoreMesh->SetHiddenInGame(true);
    }

    HeroAuraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeroAuraMesh"));
    HeroAuraMesh->SetupAttachment(RootComponent);
    HeroAuraMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -78.0f));
    HeroAuraMesh->SetRelativeScale3D(FVector(1.25f, 1.25f, 0.018f));
    HeroAuraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeroAuraMesh->SetCastShadow(false);
    HeroAuraMesh->SetHiddenInGame(true);

    if (UStaticMesh* GeneratedAuraMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        HeroAuraMesh->SetStaticMesh(GeneratedAuraMesh);
    }
    else if (UStaticMesh* GeneratedInnerAuraMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_InnerRing_250.SM_SacredCircle_InnerRing_250")))
    {
        HeroAuraMesh->SetStaticMesh(GeneratedInnerAuraMesh);
    }
    else if (HeroMeshAsset.Succeeded())
    {
        HeroAuraMesh->SetStaticMesh(HeroMeshAsset.Object);
    }

    HeroLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeroLight"));
    HeroLight->SetupAttachment(RootComponent);
    HeroLight->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
    HeroLight->SetLightColor(FLinearColor(0.55f, 0.92f, 1.0f));
    HeroLight->SetIntensity(0.22f * (2200.0f));
    HeroLight->SetAttenuationRadius(720.0f);

    HeroLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HeroLabel"));
    HeroLabel->SetupAttachment(RootComponent);
    HeroLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 235.0f));
    HeroLabel->SetHorizontalAlignment(EHTA_Center);
    HeroLabel->SetTextRenderColor(FColor(235, 255, 255));
    HeroLabel->SetWorldSize(84.0f);
    HeroLabel->SetText(FText::FromString(TEXT("HERO")));
    HeroLabel->SetHiddenInGame(true);

    StrikePulseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StrikePulseMesh"));
    StrikePulseMesh->SetupAttachment(RootComponent);
    StrikePulseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -72.0f));
    StrikePulseMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.025f));
    StrikePulseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StrikePulseMesh->SetCastShadow(false);
    StrikePulseMesh->SetHiddenInGame(true);

    if (UStaticMesh* GeneratedStrikePulseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_ExpansionPulse.SM_SacredCircle_ExpansionPulse")))
    {
        StrikePulseMesh->SetStaticMesh(GeneratedStrikePulseMesh);
    }
    else if (UStaticMesh* GeneratedStrikeRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        StrikePulseMesh->SetStaticMesh(GeneratedStrikeRingMesh);
    }

    StrikeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StrikeLight"));
    StrikeLight->SetupAttachment(RootComponent);
    StrikeLight->SetRelativeLocation(FVector(0.0f, 0.0f, 90.0f));
    StrikeLight->SetLightColor(FLinearColor(0.72f, 0.96f, 1.0f));
    StrikeLight->SetIntensity(0.18f * (0.0f));
    StrikeLight->SetAttenuationRadius(1750.0f);

    StrikeLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StrikeLabel"));
    StrikeLabel->SetupAttachment(RootComponent);
    StrikeLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
    StrikeLabel->SetHorizontalAlignment(EHTA_Center);
    StrikeLabel->SetTextRenderColor(FColor(255, 246, 170));
    StrikeLabel->SetWorldSize(44.0f);
    // Legacy world-space debug words could span the camera upside-down during
    // an attack. Contact VFX and the contextual HUD carry combat feedback now.
    StrikeLabel->SetVisibility(false);
    StrikeLabel->SetText(FText::FromString(TEXT("LIGHT STRIKE")));
    StrikeLabel->SetHiddenInGame(true);

    ProgressionComponent = CreateDefaultSubobject<ULightWarriorProgressionComponent>(TEXT("ProgressionComponent"));
}

void ALightWarriorCharacter::BeginPlay()
{
    Super::BeginPlay();

    // Match the authored spawn heading once; subsequent orbit belongs only to
    // mouse look. Absolute rotation leaves position following/lag unchanged.
    CameraBoom->SetWorldRotation(FRotator(CameraBoom->GetRelativeRotation().Pitch,
        GetActorRotation().Yaw + CameraBoom->GetRelativeRotation().Yaw, 0.0f));
    Health = MaxHealth;
    TotalDamageTaken = 0.0f;
    DamageEventCount = 0;
    bRecordPlayerInput = FParse::Param(FCommandLine::Get(), TEXT("LWRecordInput"));
    // The input-proof scenario injects real device events through the Enhanced
    // Input stack and needs the same markers to verify they arrived.
    FString AutomationScenario;
    FParse::Value(FCommandLine::Get(), TEXT("LWScenario="), AutomationScenario);
    bRecordPlayerInput |= AutomationScenario.Equals(TEXT("input-proof"), ESearchCase::IgnoreCase);
    bRecordPlayerInput |= AutomationScenario.Equals(TEXT("normal-input"), ESearchCase::IgnoreCase);

    if (bUsingSkeletalHero)
    {
        HideLegacyHeroParts();
        const FVector HandScale = GetMesh()->GetSocketTransform(TEXT("hand_r"), RTS_World).GetScale3D();
        ForgedWeaponMesh->SetRelativeLocation(FVector(0.0f, 6.0f / FMath::Max(0.001f, FMath::Abs(HandScale.Y)), 0.0f));
        ForgedWeaponMesh->SetWorldScale3D(FVector::OneVector);
        PlayHeroLoopAnim(HeroIdleAnim);
    }

    // Seed this run's resources from the persistent save so Light, Courage,
    // and Resonance Shards carry across runs and sessions.
    if (ProgressionComponent)
    {
        if (UGameInstance* GameInstance = GetGameInstance())
        {
            if (ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
            {
                if (Persistence->HasSave())
                {
                    ProgressionComponent->AddResource(ELightWarriorResource::Light, Persistence->GetSavedLight());
                    ProgressionComponent->AddResource(ELightWarriorResource::Courage, Persistence->GetSavedCourage());
                    ProgressionComponent->AddResource(ELightWarriorResource::ResonanceShards, Persistence->GetSavedResonanceShards());
                    UE_LOG(
                        LogTemp,
                        Display,
                        TEXT("LW_SAVE_SEEDED light=%.0f courage=%.0f shards=%.0f"),
                        Persistence->GetSavedLight(),
                        Persistence->GetSavedCourage(),
                        Persistence->GetSavedResonanceShards());
                }
            }
        }
    }

    if (bRecordPlayerInput)
    {
        LogRecordedInputAction(TEXT("recording_started"));
    }

    auto ApplyColor = [](UStaticMeshComponent* MeshComponent, const FLinearColor& Color)
    {
        if (!MeshComponent)
        {
            return;
        }

        UMaterialInstanceDynamic* Material = MeshComponent->CreateAndSetMaterialInstanceDynamic(0);
        if (Material)
        {
            Material->SetVectorParameterValue(TEXT("Color"), Color);
            Material->SetVectorParameterValue(TEXT("BaseColor"), Color);
        }
    };

    ApplyColor(HeroMesh, FLinearColor(0.18f, 0.74f, 0.95f));
    ApplyColor(HeroHeadMesh, FLinearColor(0.94f, 0.80f, 0.56f));
    ApplyColor(HeroLeftEyeMesh, FLinearColor(0.02f, 0.05f, 0.08f));
    ApplyColor(HeroRightEyeMesh, FLinearColor(0.02f, 0.05f, 0.08f));
    ApplyColor(HeroLeftArmMesh, FLinearColor(0.92f, 0.72f, 0.42f));
    ApplyColor(HeroRightArmMesh, FLinearColor(0.92f, 0.72f, 0.42f));
    for (int32 DetailIndex = 0; DetailIndex < HeroDetailMeshes.Num(); ++DetailIndex)
    {
        ApplyColor(HeroDetailMeshes[DetailIndex], HeroDetailColors.IsValidIndex(DetailIndex) ? HeroDetailColors[DetailIndex] : FLinearColor(0.18f, 0.40f, 0.58f));
    }
    ApplyColor(HeroCapeMesh, FLinearColor(0.12f, 0.38f, 0.72f));
    ApplyColor(HeroBackHaloMesh, FLinearColor(0.94f, 0.78f, 0.22f));
    ApplyColor(HeroHammerHandleMesh, FLinearColor(0.24f, 0.18f, 0.10f));
    ApplyColor(HeroHammerHeadMesh, FLinearColor(1.0f, 0.78f, 0.18f));
    ApplyColor(HeroHammerCoreMesh, FLinearColor(0.78f, 0.96f, 1.0f));
    ApplyColor(HeroAuraMesh, FLinearColor(0.25f, 0.95f, 1.0f));
    ApplyColor(StrikePulseMesh, FLinearColor(0.55f, 0.92f, 1.0f));
}

void ALightWarriorCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    HealingFeedbackRemaining = FMath::Max(0.0f, HealingFeedbackRemaining - DeltaSeconds);

    if (const auto* Mode = GetWorld()->GetAuthGameMode<ALightWarriorGameMode>())
    {
        if (Mode->GetRunState() != ELightWarriorRunState::Running)
        {
            bStrikeHeld = false;
            if (IsDefeated()) StartHeroDeathAnim();
            UpdateStrikePulse(DeltaSeconds);
            return;
        }
    }

    DashCooldownRemaining = FMath::Max(0.0f, DashCooldownRemaining - DeltaSeconds);
    DashTimeRemaining = FMath::Max(0.0f, DashTimeRemaining - DeltaSeconds);
    DamageFeedbackRemaining = FMath::Max(0.0f, DamageFeedbackRemaining - DeltaSeconds);
    HitGraceRemaining = FMath::Max(0.0f, HitGraceRemaining - DeltaSeconds);
    DodgeCounterRemaining = FMath::Max(0.0f, DodgeCounterRemaining - DeltaSeconds);
    CheckFallDeath();
    UpdateHeroAnimation(DeltaSeconds);

    if (IsDefeated())
    {
        return;
    }

    if (StrikeRhythm.Advance(DeltaSeconds)) ResolveLightStrike();
    if (StrikeRhythm.CanStart(bStrikeHeld, DashTimeRemaining > 0.0f)) LightStrike();

    if (bQuickstepActive && DashTimeRemaining > 0.0f)
    {
        const float Speed = LightWarriorCombat::QuickstepSpeed(DashTimeRemaining, DashDuration, DashStrength);
        auto* Movement = GetCharacterMovement();
        Movement->MaxWalkSpeed = DashStrength;
        Movement->Velocity = CommittedDashDirection * Speed + FVector(0.0f, 0.0f, Movement->Velocity.Z);
    }
    else if (bQuickstepActive)
    {
        FinishDash();
    }
    if (!bQuickstepActive)
    {
        GetCharacterMovement()->MaxWalkSpeed = StrikeRhythm.bPendingHit ? 260.0f : 600.0f;
        GetCharacterMovement()->bOrientRotationToMovement = !StrikeRhythm.bPendingHit;
    }

    ThunderHammerTimer = FMath::Max(0.0f, ThunderHammerTimer - DeltaSeconds);
    const float HeroPulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * (HasThunderHammer() ? 10.0f : 4.5f));
    HeroLight->SetIntensity(0.22f * (HasThunderHammer() ? FMath::Lerp(7200.0f, 12000.0f, HeroPulse) : FMath::Lerp(1050.0f, 2400.0f, HeroPulse)));
    HeroLight->SetLightColor(HasThunderHammer() ? FLinearColor(1.0f, 0.78f, 0.24f) : FLinearColor(0.55f, 0.92f, 1.0f));
    if (HeroLabel->IsVisible() && !HeroLabel->bHiddenInGame)
    {
        HeroLabel->SetText(HasThunderHammer() ? FText::FromString(TEXT("THUNDER HERO")) : FText::FromString(TEXT("HERO")));
        HeroLabel->SetTextRenderColor(HasThunderHammer() ? FColor(255, 222, 96) : FColor(235, 255, 255));
    }
    UpdateHeroReadability(DeltaSeconds);
    UpdateStrikePulse(DeltaSeconds);
    ApplyCirclePressure(DeltaSeconds);
}

void ALightWarriorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    bool bContextAdded = false;
    if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
    {
        if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
        {
            InputSubsystem->ClearAllMappings();
            if (DefaultMappingContext)
            {
                InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
                bContextAdded = true;
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_CONTEXT added=%d context=%d move=%d controller=%d"),
        bContextAdded ? 1 : 0,
        DefaultMappingContext ? 1 : 0,
        MoveAction ? 1 : 0,
        GetController() ? 1 : 0);

    UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!EnhancedInput)
    {
        UE_LOG(LogTemp, Error, TEXT("LW_INPUT expected UEnhancedInputComponent; check DefaultInput.ini DefaultInputComponentClass"));
        return;
    }

    if (MoveAction)
    {
        EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALightWarriorCharacter::Move);
    }
    if (LookAction)
    {
        EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALightWarriorCharacter::Look);
    }
    if (DashAction)
    {
        EnhancedInput->BindAction(DashAction, ETriggerEvent::Started, this, &ALightWarriorCharacter::StartDash);
    }
    if (StrikeAction)
    {
        EnhancedInput->BindAction(StrikeAction, ETriggerEvent::Started, this, &ALightWarriorCharacter::BeginStrikeInput);
        EnhancedInput->BindAction(StrikeAction, ETriggerEvent::Completed, this, &ALightWarriorCharacter::EndStrikeInput);
        EnhancedInput->BindAction(StrikeAction, ETriggerEvent::Canceled, this, &ALightWarriorCharacter::EndStrikeInput);
    }
    if (PauseAction)
    {
        EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &ALightWarriorCharacter::TogglePauseMenu);
    }
}

void ALightWarriorCharacter::Move(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    MoveForward(Axis.Y);
    MoveRight(Axis.X);
}

void ALightWarriorCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    Turn(Axis.X);
    LookUp(Axis.Y);
}

void ALightWarriorCharacter::TogglePauseMenu()
{
    bStrikeHeld = false;
    StrikeRhythm.Buffer = 0.0f;
    if (UWorld* World = GetWorld())
    {
        if (ULightWarriorShellSubsystem* Shell = World->GetSubsystem<ULightWarriorShellSubsystem>())
        {
            Shell->TogglePauseMenu();
        }
    }
}

float ALightWarriorCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    if (IsDefeated() || DamageAmount <= 0.0f) return 0.0f;
    const bool bEnemyStrike = Cast<AShadowEnemy>(DamageCauser) != nullptr;
    if (bEnemyStrike && LightWarriorCombat::DodgeEvadesEnemyHit(DashTimeRemaining, DashDuration))
    {
        if (!bCounterEarnedThisDash)
        {
            bCounterEarnedThisDash = true;
            DodgeCounterRemaining = 2.0f;
            UE_LOG(LogTemp, Display, TEXT("LW_PERFECT_DODGE counter_window=2.0"));
            ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::Dash, GetActorLocation(), 1.0f);
        }
        return 0.0f;
    }
    // A crowd cannot erase the health bar in one frame. Environmental damage is
    // separate: dash is not immunity to darkness, falling, or scripted hazards.
    if (bEnemyStrike && HitGraceRemaining > 0.0f) return 0.0f;
    const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    if (AppliedDamage <= 0.0f || IsDefeated())
    {
        return AppliedDamage;
    }

    const float PreviousHealth = Health;
    Health = FMath::Max(0.0f, Health - AppliedDamage);
    const float ActualDamage = FMath::Max(0.0f, PreviousHealth - Health);
    if (ActualDamage > 0.0f)
    {
        TotalDamageTaken += ActualDamage;
        ++DamageEventCount;
        if (bEnemyStrike) HitGraceRemaining = 0.45f;
        DamageFeedbackRemaining = DamageFeedbackDuration;
        StrikeLight->SetLightColor(FLinearColor(1.0f, 0.16f, 0.18f));
        StrikeLight->SetIntensity(0.18f * (18000.0f));
        StrikeLight->SetAttenuationRadius(1100.0f);
        UE_LOG(LogTemp, Display, TEXT("LW_PLAYER_DAMAGE amount=%.1f health=%.1f events=%d"), ActualDamage, Health, DamageEventCount);
    }
    return AppliedDamage;
}

void ALightWarriorCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
    KillFromFall();
}

void ALightWarriorCharacter::GrantThunderHammer(float DurationSeconds)
{
    ThunderHammerTimer = FMath::Max(ThunderHammerTimer, DurationSeconds);

    if (ProgressionComponent)
    {
        ProgressionComponent->AddResource(ELightWarriorResource::Courage, 20.0f);
        ProgressionComponent->RecordRestoration(25.0f);
    }
}

float ALightWarriorCharacter::RestoreHealth(float Amount)
{
    if (!FMath::IsFinite(Amount) || Amount <= 0.0f || IsDefeated()) return 0.0f;
    const float Previous = Health;
    Health = FMath::Min(MaxHealth, Health + Amount);
    const float Actual = Health - Previous;
    if (Actual > 0.0f) { LastHealingAmount = Actual; HealingFeedbackRemaining = 1.8f; }
    return Actual;
}

void ALightWarriorCharacter::TriggerLightStrike()
{
    LightStrike();
}

bool ALightWarriorCharacter::InvestTempleOffering()
{
    if (!ProgressionComponent)
    {
        return false;
    }

    const float LightCost = 45.0f;
    const float ShardCost = 3.0f;
    if (ProgressionComponent->GetResource(ELightWarriorResource::Light) < LightCost
        || ProgressionComponent->GetResource(ELightWarriorResource::ResonanceShards) < ShardCost)
    {
        return false;
    }

    const bool bSpentLight = ProgressionComponent->SpendResource(ELightWarriorResource::Light, LightCost);
    const bool bSpentShards = ProgressionComponent->SpendResource(ELightWarriorResource::ResonanceShards, ShardCost);
    if (!bSpentLight || !bSpentShards)
    {
        return false;
    }

    ProgressionComponent->AddResource(ELightWarriorResource::AetherCharge, 1.0f);
    ProgressionComponent->AddResource(ELightWarriorResource::Courage, 12.0f);
    UE_LOG(LogTemp, Display, TEXT("LW_TEMPLE_OFFERING_SPENT light=%.0f shards=%.0f"), LightCost, ShardCost);
    return true;
}

void ALightWarriorCharacter::MoveForward(float Value)
{
    if (FMath::IsNearlyZero(Value))
    {
        return;
    }

    const FRotator CameraYaw(0.0f, CameraBoom ? CameraBoom->GetComponentRotation().Yaw : GetActorRotation().Yaw, 0.0f);
    AddMovementInput(CameraYaw.Vector(), Value);
    if (bRecordPlayerInput && GetWorld() && GetWorld()->GetTimeSeconds() - LastRecordedMoveInputTime >= 0.35f)
    {
        LastRecordedMoveInputTime = GetWorld()->GetTimeSeconds();
        LogRecordedInputAction(TEXT("move"), FString::Printf(TEXT("axis=forward value=%.2f"), Value));
    }
}

void ALightWarriorCharacter::MoveRight(float Value)
{
    if (FMath::IsNearlyZero(Value))
    {
        return;
    }

    const FRotator CameraYaw(0.0f, CameraBoom ? CameraBoom->GetComponentRotation().Yaw : GetActorRotation().Yaw, 0.0f);
    AddMovementInput(FRotationMatrix(CameraYaw).GetUnitAxis(EAxis::Y), Value);
    if (bRecordPlayerInput && GetWorld() && GetWorld()->GetTimeSeconds() - LastRecordedMoveInputTime >= 0.35f)
    {
        LastRecordedMoveInputTime = GetWorld()->GetTimeSeconds();
        LogRecordedInputAction(TEXT("move"), FString::Printf(TEXT("axis=right value=%.2f"), Value));
    }
}

float ALightWarriorCharacter::GetUserLookSensitivity() const
{
    if (const UGameInstance* GameInstance = GetGameInstance())
    {
        if (const ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
        {
            return Persistence->GetMouseSensitivity();
        }
    }
    return 1.0f;
}

void ALightWarriorCharacter::Turn(float Value)
{
    if (FMath::IsNearlyZero(Value) || !CameraBoom)
    {
        return;
    }

    const FRotator CurrentRotation = CameraBoom->GetRelativeRotation();
    CameraBoom->SetRelativeRotation(FRotator(CurrentRotation.Pitch, CurrentRotation.Yaw + Value * CameraYawSensitivity * GetUserLookSensitivity(), 0.0f));
    if (bRecordPlayerInput && GetWorld() && GetWorld()->GetTimeSeconds() - LastRecordedLookInputTime >= 0.35f)
    {
        LastRecordedLookInputTime = GetWorld()->GetTimeSeconds();
        LogRecordedInputAction(TEXT("look"), FString::Printf(TEXT("axis=yaw value=%.2f"), Value));
    }
}

void ALightWarriorCharacter::LookUp(float Value)
{
    if (FMath::IsNearlyZero(Value) || !CameraBoom)
    {
        return;
    }

    const FRotator CurrentRotation = CameraBoom->GetRelativeRotation();
    const float NewPitch = FMath::Clamp(CurrentRotation.Pitch + Value * CameraPitchSensitivity * GetUserLookSensitivity(), MinCameraPitch, MaxCameraPitch);
    CameraBoom->SetRelativeRotation(FRotator(NewPitch, CurrentRotation.Yaw, 0.0f));
    if (bRecordPlayerInput && GetWorld() && GetWorld()->GetTimeSeconds() - LastRecordedLookInputTime >= 0.35f)
    {
        LastRecordedLookInputTime = GetWorld()->GetTimeSeconds();
        LogRecordedInputAction(TEXT("look"), FString::Printf(TEXT("axis=pitch value=%.2f"), Value));
    }
}

void ALightWarriorCharacter::StartDash()
{
    if (IsDefeated() || DashCooldownRemaining > 0.0f)
    {
        return;
    }

    PlayHeroActionAnim(HeroDashAnim, 0.30f);
    StrikeRhythm.CancelForDodge();
    bCounterEarnedThisDash = false;

    FVector RawDashDirection = GetLastMovementInputVector();
    if (RawDashDirection.IsNearlyZero())
    {
        RawDashDirection = GetVelocity();
    }
    if (RawDashDirection.IsNearlyZero())
    {
        RawDashDirection = GetActorForwardVector();
    }
    CommittedDashDirection = FVector(RawDashDirection.X, RawDashDirection.Y, 0.0f).GetSafeNormal();
    DashStartLocation = GetActorLocation();
    bQuickstepActive = true;

    GetCharacterMovement()->GroundFriction = DashFriction;
    GetCharacterMovement()->BrakingDecelerationWalking = 0.0f;
    GetCharacterMovement()->MaxWalkSpeed = DashStrength;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->Velocity = CommittedDashDirection * DashStrength + FVector(0.0f, 0.0f, GetCharacterMovement()->Velocity.Z);
    DashTimeRemaining = DashDuration;
    DashCooldownRemaining = DashCooldown;
    StrikeLight->SetLightColor(FLinearColor(0.55f, 0.92f, 1.0f));
    StrikeLight->SetIntensity(0.18f * (9500.0f));
    StrikeLight->SetAttenuationRadius(950.0f);
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::Dash, GetActorLocation(), 0.85f);
    LogRecordedInputAction(TEXT("dash"));
}

void ALightWarriorCharacter::FinishDash()
{
    if (bQuickstepActive)
        UE_LOG(LogTemp, Display, TEXT("LW_QUICKSTEP_END distance=%.1f"), FVector::Dist2D(DashStartLocation, GetActorLocation()));
    bQuickstepActive = false;
    GetCharacterMovement()->GroundFriction = NormalGroundFriction;
    GetCharacterMovement()->BrakingDecelerationWalking = NormalBrakingDeceleration;
    GetCharacterMovement()->MaxWalkSpeed = 600.0f;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    const FVector Velocity = GetCharacterMovement()->Velocity;
    GetCharacterMovement()->Velocity = Velocity.GetClampedToMaxSize2D(600.0f);
}

void ALightWarriorCharacter::BeginStrikeInput()
{
    bStrikeHeld = true;
    LightStrike();
}

void ALightWarriorCharacter::EndStrikeInput()
{
    bStrikeHeld = false;
}

void ALightWarriorCharacter::LightStrike()
{
    if (IsDefeated())
    {
        return;
    }

    if (StrikeRhythm.Recovery > 0.0f || DashTimeRemaining > 0.0f)
    {
        // One buffered intent, not a queue of accidental attacks. Mash speed
        // never increases DPS; an early click expires before the recovery ends.
        StrikeRhythm.Buffer = 0.18f;
        return;
    }

    // Quick follow-up strikes chain a 3-hit combo: faster swings, more damage.
    const float NowSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    ComboStep = (NowSeconds - LastStrikeTimeSeconds <= ComboWindowSeconds) ? (ComboStep + 1) % 3 : 0;
    LastStrikeTimeSeconds = NowSeconds;
    static constexpr float ComboAnimRate[3] = { 1.0f, 1.15f, 1.3f };
    static constexpr float Windups[3] = { 0.10f, 0.12f, 0.20f };
    static constexpr float Recoveries[3] = { 0.32f, 0.36f, 0.56f };
    StrikeRhythm.Begin(Windups[ComboStep], Recoveries[ComboStep]);
    bStrikeCounter = HasDodgeCounter();
    bStrikeHammer = HasThunderHammer();
    DodgeCounterRemaining = 0.0f;

    // Gentle frontal assistance makes nearby strikes dependable while preserving
    // facing and misses. Never snap behind the player or through architecture.
    AShadowEnemy* Assist = nullptr;
    float BestScore = TNumericLimits<float>::Max();
    for (TActorIterator<AShadowEnemy> It(GetWorld()); It; ++It)
    {
        if (It->IsDying()) continue;
        const FVector Offset = It->GetActorLocation() - GetActorLocation();
        const float Dot = FVector::DotProduct(GetActorForwardVector(), Offset.GetSafeNormal2D());
        if (Offset.Size2D() > 420.0f || Dot < 0.45f) continue;
        FHitResult Wall;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(StrikeAssistOcclusion), false, this);
        Query.AddIgnoredActor(*It);
        if (GetWorld()->LineTraceSingleByChannel(Wall, GetActorLocation(), It->GetActorLocation(), ECC_WorldStatic, Query)) continue;
        const float Score = Offset.Size2D() + (1.0f - Dot) * 200.0f;
        if (Score < BestScore) { BestScore = Score; Assist = *It; }
    }
    if (Assist) SetActorRotation((Assist->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());

    PlayHeroActionAnim(HeroAttackAnim, 0.55f / ComboAnimRate[ComboStep]);
    if (bUsingSkeletalHero && GetMesh())
    {
        GetMesh()->SetPlayRate(ComboAnimRate[ComboStep]);
    }

    LogRecordedInputAction(bStrikeHammer ? TEXT("thunder_strike") : TEXT("light_strike"));
    UE_LOG(LogTemp, Display, TEXT("LW_STRIKE_BEGIN step=%d windup=%.2f recovery=%.2f counter=%d"), ComboStep + 1,
        Windups[ComboStep], Recoveries[ComboStep], bStrikeCounter ? 1 : 0);
}

void ALightWarriorCharacter::ResolveLightStrike()
{
    if (IsDefeated()) return;
    static constexpr float ComboDamageMultiplier[3] = { 1.0f, 1.2f, 1.8f };
    const float DamageAmount = (bStrikeHammer ? 80.0f : 35.0f) * ComboDamageMultiplier[ComboStep] * (bStrikeCounter ? 1.5f : 1.0f);
    bool bHitDarkness = false;
    StrikePulseTimer = StrikePulseDuration;
    // Niagara strike burst; the scaled-mesh pulse only runs as a fallback.
    if (!FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_Strike.NS_LW_Strike"), GetActorLocation(), HasThunderHammer() ? 1.8f : 1.2f))
    {
        StrikePulseMesh->SetHiddenInGame(false);
    }
    StrikeLabel->SetHiddenInGame(false);
    StrikeLabel->SetText(HasThunderHammer() ? FText::FromString(TEXT("THUNDER STRIKE")) : FText::FromString(TEXT("LIGHT STRIKE")));
    StrikeLabel->SetTextRenderColor(HasThunderHammer() ? FColor(255, 210, 72) : FColor(210, 250, 255));
    ULightWarriorAudio::PlaySfx(this, HasThunderHammer() ? ELightWarriorSfx::HammerSlam : ELightWarriorSfx::LightStrike, GetActorLocation(), HasThunderHammer() ? 1.05f : 0.8f);

    // Weapon-arc sweeps replace the old 360-degree radial overlap: the swing
    // covers a frontal arc with real reach, so strikes are aimed and missable.
    TSet<AShadowEnemy*> HitEnemies;
    const float Reach = HasThunderHammer() ? 340.0f : 260.0f;
    const float SweepRadius = HasThunderHammer() ? 140.0f : 100.0f;
    const FVector Origin = GetActorLocation();
    const FVector Forward = GetActorForwardVector();
    static constexpr float ArcAngles[3] = { -38.0f, 0.0f, 38.0f };
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LightStrikeSweep), false, this);
    for (const float Angle : ArcAngles)
    {
        const FVector Direction = Forward.RotateAngleAxis(Angle, FVector::UpVector);
        TArray<FHitResult> SweepHits;
        GetWorld()->SweepMultiByObjectType(
            SweepHits,
            Origin + Direction * 40.0f,
            Origin + Direction * Reach,
            FQuat::Identity,
            FCollisionObjectQueryParams(ECC_Pawn),
            FCollisionShape::MakeSphere(SweepRadius),
            QueryParams);
        for (const FHitResult& SweepHit : SweepHits)
        {
            if (AShadowEnemy* Enemy = Cast<AShadowEnemy>(SweepHit.GetActor()))
            {
                if (Enemy->IsDying()) continue;
                FHitResult Wall;
                FCollisionQueryParams Occlusion(SCENE_QUERY_STAT(StrikeOcclusion), false, this);
                Occlusion.AddIgnoredActor(Enemy);
                if (!GetWorld()->LineTraceSingleByChannel(Wall, Origin, Enemy->GetActorLocation(), ECC_WorldStatic, Occlusion)) HitEnemies.Add(Enemy);
            }
        }
    }

    for (AShadowEnemy* Enemy : HitEnemies)
    {
        UGameplayStatics::ApplyDamage(Enemy, DamageAmount, GetController(), this, UDamageType::StaticClass());
        Enemy->ReactToWeaponHit(Origin);
        bHitDarkness = true;
    }

    UE_LOG(LogTemp, Display, TEXT("LW_COMBO step=%d hits=%d damage=%.0f"), ComboStep + 1, HitEnemies.Num(), DamageAmount);

    if (bHitDarkness)
    {
        ApplyHitStop(0.05f + ComboStep * 0.02f);
    }

    if (bHitDarkness)
    {
        if (bStrikeCounter)
        {
            Health = FMath::Min(MaxHealth, Health + 6.0f);
            UE_LOG(LogTemp, Display, TEXT("LW_DODGE_COUNTER_HIT heal=6 damage=%.0f"), DamageAmount);
        }
        StrikeLabel->SetText(HasThunderHammer() ? FText::FromString(TEXT("SHADOW BROKEN")) : FText::FromString(TEXT("LIGHT EXPANDS")));
        StrikeLabel->SetTextRenderColor(FColor(255, 242, 128));

        if (ASacredCircle* Circle = FindSacredCircle())
        {
            Circle->ExpandFromCombat(StrikeExpansionAmount * (bStrikeHammer ? 2.4f : (bStrikeCounter ? 1.8f : 1.0f)));
        }

        if (ProgressionComponent)
        {
            ProgressionComponent->RecordRestoration(HasThunderHammer() ? 18.0f : 8.0f);
        }
    }
}

void ALightWarriorCharacter::ApplyHitStop(float DurationSeconds)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    UGameplayStatics::SetGlobalTimeDilation(World, 0.05f);
    UE_LOG(LogTemp, Display, TEXT("LW_HIT_STOP duration=%.2f"), DurationSeconds);

    // Real-time restore: the world clock is dilated during the stop.
    TWeakObjectPtr<ALightWarriorCharacter> WeakThis(this);
    FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateLambda([WeakThis](float)
        {
            if (WeakThis.IsValid() && WeakThis->GetWorld())
            {
                UGameplayStatics::SetGlobalTimeDilation(WeakThis->GetWorld(), 1.0f);
            }
            return false;
        }),
        DurationSeconds);
}

void ALightWarriorCharacter::UpdateStrikePulse(float DeltaSeconds)
{
    StrikePulseTimer = FMath::Max(0.0f, StrikePulseTimer - DeltaSeconds);
    if (StrikePulseTimer <= 0.0f)
    {
        StrikePulseMesh->SetHiddenInGame(true);
        StrikeLabel->SetHiddenInGame(true);
        if (DamageFeedbackRemaining > 0.0f)
        {
            const float DamageFlash = FMath::Square(DamageFeedbackRemaining / FMath::Max(0.01f, DamageFeedbackDuration));
            StrikeLight->SetLightColor(FLinearColor(1.0f, 0.16f, 0.18f));
            StrikeLight->SetIntensity(0.18f * (18000.0f * DamageFlash));
            StrikeLight->SetAttenuationRadius(1100.0f);
        }
        else
        {
            StrikeLight->SetIntensity(0.18f * (0.0f));
        }
        return;
    }

    const float Alpha = 1.0f - (StrikePulseTimer / StrikePulseDuration);
    const float PulseRadius = HasThunderHammer()
        ? FMath::Lerp(2.0f, 15.0f, Alpha)
        : FMath::Lerp(1.4f, 9.0f, Alpha);
    const float Flash = FMath::Square(1.0f - Alpha);

    const float PulseMeshRadius = StrikePulseMesh->GetStaticMesh() ? FMath::Max(1.0f, StrikePulseMesh->GetStaticMesh()->GetBounds().BoxExtent.X) : 50.0f;
    const float PulseScale = PulseRadius * 50.0f / PulseMeshRadius;
    StrikePulseMesh->SetRelativeScale3D(FVector(PulseScale, PulseScale, 0.025f));
    StrikeLight->SetIntensity(0.18f * (HasThunderHammer() ? 26000.0f * Flash : 15000.0f * Flash));
    StrikeLight->SetLightColor(HasThunderHammer() ? FLinearColor(1.0f, 0.74f, 0.18f) : FLinearColor(0.72f, 0.96f, 1.0f));
    StrikeLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f + Alpha * 45.0f));
}

void ALightWarriorCharacter::UpdateHeroReadability(float DeltaSeconds)
{
    const float SpeedAlpha = FMath::Clamp(GetVelocity().Size2D() / FMath::Max(1.0f, GetCharacterMovement()->MaxWalkSpeed), 0.0f, 1.0f);
    const float DashAlpha = DashTimeRemaining > 0.0f ? 1.0f : 0.0f;
    const float ThunderAlpha = HasThunderHammer() ? 1.0f : 0.0f;
    const float DamageAlpha = DamageFeedbackDuration > 0.0f ? FMath::Clamp(DamageFeedbackRemaining / DamageFeedbackDuration, 0.0f, 1.0f) : 0.0f;
    const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * (HasThunderHammer() ? 13.0f : 7.0f));

    if (CameraBoom)
    {
        const float TargetArmLength = 620.0f - DashAlpha * 46.0f + ThunderAlpha * 30.0f - DamageAlpha * 18.0f;
        CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArmLength, DeltaSeconds, 8.0f);
        CameraBoom->CameraLagSpeed = FMath::FInterpTo(CameraBoom->CameraLagSpeed, DashAlpha > 0.0f ? 18.0f : 13.0f, DeltaSeconds, 7.0f);
        CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, FVector(0.0f, 0.0f, 35.0f + ThunderAlpha * 9.0f + DamageAlpha * 5.0f), DeltaSeconds, 7.5f);
    }

    if (FollowCamera)
    {
        const float TargetFov = 68.0f + SpeedAlpha * 1.5f + DashAlpha * 4.0f + ThunderAlpha * 2.0f + DamageAlpha * 2.0f;
        FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFov, DeltaSeconds, 8.0f));
    }

    if (HeroAuraMesh)
    {
        const float AuraMeshRadius = HeroAuraMesh->GetStaticMesh() ? FMath::Max(1.0f, HeroAuraMesh->GetStaticMesh()->GetBounds().BoxExtent.X) : 50.0f;
        const float AuraScale = (60.0f + SpeedAlpha * 10.0f + DashAlpha * 25.0f + ThunderAlpha * 20.0f + Pulse * 5.0f) / AuraMeshRadius;
        HeroAuraMesh->SetHiddenInGame(false);
        HeroAuraMesh->SetRelativeScale3D(FVector(AuraScale, AuraScale, 0.035f));
        HeroAuraMesh->SetRelativeRotation(FRotator(0.0f, GetWorld()->GetTimeSeconds() * (HasThunderHammer() ? 72.0f : 34.0f), 0.0f));
    }

    if (!bUsingSkeletalHero && HeroBackHaloMesh && HeroBackHaloMesh->GetStaticMesh())
    {
        const float HaloScale = 78.0f * (1.0f + ThunderAlpha * 0.10f + DashAlpha * 0.06f + Pulse * 0.035f);
        HeroBackHaloMesh->SetRelativeScale3D(FVector(HaloScale, HaloScale, HaloScale));
        HeroBackHaloMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -62.0f + ThunderAlpha * 8.0f + Pulse * 3.0f));
    }

    if (!bUsingSkeletalHero && HeroCapeMesh && HeroCapeMesh->GetStaticMesh())
    {
        const float CapeLift = SpeedAlpha * 6.0f + DashAlpha * 13.0f + ThunderAlpha * 5.0f;
        const float CapeScale = 74.0f * (1.0f + SpeedAlpha * 0.025f + DashAlpha * 0.04f);
        HeroCapeMesh->SetRelativeScale3D(FVector(CapeScale, CapeScale, CapeScale));
        HeroCapeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f + CapeLift));
    }

    if (bUsingSkeletalHero)
    {
        // One metre-scaled, grip-origin mesh follows the actual animated hand.
        // Do not revive the old off-origin multipart hammer when power is active.
        UStaticMesh* DesiredWeapon = HasThunderHammer() ? ForgedHammerAsset : ForgedSwordAsset;
        if (ForgedWeaponMesh && ForgedWeaponMesh->GetStaticMesh() != DesiredWeapon)
        {
            ForgedWeaponMesh->SetStaticMesh(DesiredWeapon);
            UE_LOG(LogTemp, Display, TEXT("LW_FORGED_WEAPON equipped=%s hand=%s"),
                DesiredWeapon ? *DesiredWeapon->GetName() : TEXT("missing"), *ForgedWeaponMesh->GetAttachSocketName().ToString());
        }
        const bool bHideHammer = true;
        if (HeroHammerHandleMesh)
        {
            HeroHammerHandleMesh->SetHiddenInGame(bHideHammer);
        }
        if (HeroHammerHeadMesh)
        {
            HeroHammerHeadMesh->SetHiddenInGame(bHideHammer);
        }
        if (HeroHammerCoreMesh)
        {
            HeroHammerCoreMesh->SetHiddenInGame(bHideHammer);
        }
        return;
    }

    if (HeroHammerHeadMesh)
    {
        if (bUsingGeneratedHammerMesh)
        {
            HeroHammerHeadMesh->SetHiddenInGame(true);
        }
        const float HammerGlowScale = 1.0f + ThunderAlpha * 0.28f + DashAlpha * 0.12f + Pulse * ThunderAlpha * 0.16f;
        const FVector BaseHammerScale = bUsingGeneratedHammerMesh
            ? FVector(18.0f, 18.0f, 18.0f)
            : FVector(0.82f, 0.30f, 0.28f);
        HeroHammerHeadMesh->SetRelativeScale3D(BaseHammerScale * HammerGlowScale);
        if (bUsingGeneratedHammerMesh)
        {
            const float HammerLift = ThunderAlpha * 30.0f + DashAlpha * 12.0f + Pulse * ThunderAlpha * 8.0f;
            HeroHammerHeadMesh->SetRelativeLocation(FVector(42.0f, 80.0f, 146.0f + HammerLift));
            HeroHammerHeadMesh->SetRelativeRotation(FRotator(-ThunderAlpha * 18.0f, 0.0f, -18.0f + DashAlpha * 12.0f));
        }
    }

    if (bUsingGeneratedHammerMesh && HeroHammerHandleMesh)
    {
        HeroHammerHandleMesh->SetHiddenInGame(true);
        const float HammerGlowScale = 1.0f + ThunderAlpha * 0.12f + DashAlpha * 0.08f;
        const float HammerLift = ThunderAlpha * 30.0f + DashAlpha * 12.0f + Pulse * ThunderAlpha * 8.0f;
        HeroHammerHandleMesh->SetRelativeScale3D(FVector(4.0f, 4.0f, 4.0f) * HammerGlowScale);
        HeroHammerHandleMesh->SetRelativeLocation(FVector(42.0f, 68.0f, 128.0f + HammerLift));
        HeroHammerHandleMesh->SetRelativeRotation(FRotator(-ThunderAlpha * 18.0f, 0.0f, -18.0f + DashAlpha * 12.0f));
    }

    if (bUsingGeneratedHammerMesh && HeroHammerCoreMesh)
    {
        const float CoreGlowScale = 1.0f + ThunderAlpha * 0.36f + DashAlpha * 0.10f + Pulse * (ThunderAlpha ? 0.20f : 0.06f);
        const float HammerLift = ThunderAlpha * 30.0f + DashAlpha * 12.0f + Pulse * ThunderAlpha * 8.0f;
        HeroHammerCoreMesh->SetRelativeScale3D(FVector(0.58f, 0.58f, 0.58f) * CoreGlowScale);
        HeroHammerCoreMesh->SetRelativeLocation(FVector(52.0f, 82.0f, 142.0f + HammerLift * 0.65f));
        HeroHammerCoreMesh->SetRelativeRotation(FRotator(-ThunderAlpha * 18.0f, 0.0f, -18.0f + DashAlpha * 12.0f));
    }

    if (!bUsingGeneratedHeroMesh && HeroLeftArmMesh && HeroRightArmMesh)
    {
        const float ArmSwing = FMath::Sin(GetWorld()->GetTimeSeconds() * 10.0f) * SpeedAlpha * 7.0f;
        HeroLeftArmMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, -28.0f - ArmSwing));
        HeroRightArmMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 24.0f + ArmSwing));
    }
}

void ALightWarriorCharacter::LogRecordedInputAction(const TCHAR* ActionName, const FString& Details) const
{
    if (!bRecordPlayerInput)
    {
        return;
    }

    const float TimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    const FVector Location = GetActorLocation();
    if (Details.IsEmpty())
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_PLAYER_INPUT_ACTION %s time=%.2f location=V(X=%.2f, Y=%.2f, Z=%.2f)"),
            ActionName,
            TimeSeconds,
            Location.X,
            Location.Y,
            Location.Z);
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_PLAYER_INPUT_ACTION %s time=%.2f location=V(X=%.2f, Y=%.2f, Z=%.2f) %s"),
        ActionName,
        TimeSeconds,
        Location.X,
        Location.Y,
        Location.Z,
        *Details);
}

void ALightWarriorCharacter::CheckFallDeath()
{
    if (!bKilledByFall && GetActorLocation().Z <= FallDeathZ)
    {
        KillFromFall();
    }
}

void ALightWarriorCharacter::KillFromFall()
{
    if (bKilledByFall)
    {
        return;
    }

    bKilledByFall = true;
    Health = 0.0f;
    ThunderHammerTimer = 0.0f;
    DashTimeRemaining = 0.0f;
    FinishDash();
}

void ALightWarriorCharacter::HideLegacyHeroParts()
{
    const TArray<UStaticMeshComponent*> LegacyParts = {
        HeroMesh, HeroHeadMesh, HeroLeftEyeMesh, HeroRightEyeMesh,
        HeroLeftArmMesh, HeroRightArmMesh, HeroCapeMesh, HeroBackHaloMesh,
        HeroHammerHandleMesh, HeroHammerHeadMesh, HeroHammerCoreMesh
    };
    for (UStaticMeshComponent* Part : LegacyParts)
    {
        if (Part)
        {
            Part->SetHiddenInGame(true);
            Part->SetVisibility(false, true);
        }
    }
    for (UStaticMeshComponent* Detail : HeroDetailMeshes)
    {
        if (Detail)
        {
            Detail->SetHiddenInGame(true);
            Detail->SetVisibility(false, true);
        }
    }

    // The Thunder Hammer follows the skeletal right hand instead of floating
    // beside the old static assembly.
    if (GetMesh())
    {
        const FAttachmentTransformRules AttachRules(EAttachmentRule::KeepRelative, false);
        if (HeroHammerHandleMesh)
        {
            HeroHammerHandleMesh->AttachToComponent(GetMesh(), AttachRules, TEXT("hand_r"));
            HeroHammerHandleMesh->SetRelativeLocation(FVector(0.0f, 6.0f, 2.0f));
            HeroHammerHandleMesh->SetRelativeRotation(FRotator(75.0f, 0.0f, 0.0f));
            HeroHammerHandleMesh->SetRelativeScale3D(FVector(3.2f, 3.2f, 3.2f));
        }
        if (HeroHammerHeadMesh)
        {
            HeroHammerHeadMesh->AttachToComponent(GetMesh(), AttachRules, TEXT("hand_r"));
            HeroHammerHeadMesh->SetRelativeLocation(FVector(0.0f, 8.0f, 30.0f));
            HeroHammerHeadMesh->SetRelativeRotation(FRotator(75.0f, 0.0f, 0.0f));
            HeroHammerHeadMesh->SetRelativeScale3D(FVector(14.0f, 14.0f, 14.0f));
        }
        if (HeroHammerCoreMesh)
        {
            HeroHammerCoreMesh->AttachToComponent(GetMesh(), AttachRules, TEXT("hand_r"));
            HeroHammerCoreMesh->SetRelativeLocation(FVector(0.0f, 8.0f, 30.0f));
            HeroHammerCoreMesh->SetRelativeRotation(FRotator(75.0f, 0.0f, 0.0f));
            HeroHammerCoreMesh->SetRelativeScale3D(FVector(15.0f, 15.0f, 15.0f));
        }
    }
}

void ALightWarriorCharacter::UpdateHeroAnimation(float DeltaSeconds)
{
    if (!bUsingSkeletalHero)
    {
        return;
    }

    if (bDeathAnimStarted)
    {
        return;
    }

    if (IsDefeated())
    {
        StartHeroDeathAnim();
        return;
    }

    if (HeroAnimActionLockRemaining > 0.0f)
    {
        HeroAnimActionLockRemaining -= DeltaSeconds;
        LastAnimSampleLocation = GetActorLocation();
        return;
    }

    // Measure actual displacement instead of CharacterMovement velocity so
    // locomotion reads correctly even when headless capture slides the actor.
    const FVector CurrentLocation = GetActorLocation();
    const float FrameSpeed = DeltaSeconds > UE_SMALL_NUMBER
        ? FVector::Dist2D(CurrentLocation, LastAnimSampleLocation) / DeltaSeconds
        : 0.0f;
    LastAnimSampleLocation = CurrentLocation;
    PlayHeroLoopAnim(FrameSpeed > 60.0f ? HeroRunAnim : HeroIdleAnim);
    if (GetMesh()) GetMesh()->SetPlayRate(FrameSpeed > 60.0f ? FMath::Clamp(FrameSpeed / 450.0f, 0.65f, 1.55f) : 1.0f);
}

void ALightWarriorCharacter::PlayHeroLoopAnim(UAnimSequence* Anim)
{
    if (!bUsingSkeletalHero || !Anim || CurrentHeroLoopAnim == Anim || !GetMesh())
    {
        return;
    }

    CurrentHeroLoopAnim = Anim;
    GetMesh()->PlayAnimation(Anim, true);
    UE_LOG(LogTemp, Display, TEXT("LW_ANIM_STATE hero_loop=%s"), *Anim->GetName());
}

void ALightWarriorCharacter::PlayHeroActionAnim(UAnimSequence* Anim, float LockSeconds)
{
    if (!bUsingSkeletalHero || !Anim || bDeathAnimStarted || !GetMesh())
    {
        return;
    }

    CurrentHeroLoopAnim = nullptr;
    GetMesh()->PlayAnimation(Anim, false);
    HeroAnimActionLockRemaining = LockSeconds;
    UE_LOG(LogTemp, Display, TEXT("LW_ANIM_STATE hero_action=%s"), *Anim->GetName());
}

void ALightWarriorCharacter::StartHeroDeathAnim()
{
    if (bDeathAnimStarted) return; // repeated damage after defeat must not restart the pose every tick
    bDeathAnimStarted = true;
    if (!bUsingSkeletalHero || !HeroDeathAnim || !GetMesh())
    {
        return;
    }

    CurrentHeroLoopAnim = nullptr;
    GetMesh()->PlayAnimation(HeroDeathAnim, false);
    UE_LOG(LogTemp, Display, TEXT("LW_ANIM_STATE hero_death=1"));

    // Freeze near the end so the pose holds instead of snapping back.
    if (UWorld* World = GetWorld())
    {
        FTimerHandle FreezeHandle;
        World->GetTimerManager().SetTimer(
            FreezeHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (GetMesh())
                {
                    GetMesh()->bPauseAnims = true;
                }
            }),
            HeroDeathAnim->GetPlayLength() * 0.85f,
            false);
    }
}

void ALightWarriorCharacter::ApplyCirclePressure(float DeltaSeconds)
{
    const ASacredCircle* Circle = FindSacredCircle();
    if (!Circle)
    {
        return;
    }

    const bool bInsideCircle = Circle->IsInsideCircle(GetActorLocation());
    if (bInsideCircle)
    {
        bWasInsideCircle = true;
        bAwardedCurrentExcursion = false;
        return;
    }

    if (bWasInsideCircle && !bAwardedCurrentExcursion && ProgressionComponent)
    {
        ProgressionComponent->RecordBraveExcursion();
        bAwardedCurrentExcursion = true;
    }

    bWasInsideCircle = false;
    Health = FMath::Max(0.0f, Health - OutsideCircleDamagePerSecond * DeltaSeconds);
}

ASacredCircle* ALightWarriorCharacter::FindSacredCircle() const
{
    if (CachedSacredCircle.IsValid()) return CachedSacredCircle.Get();
    for (TActorIterator<ASacredCircle> It(GetWorld()); It; ++It)
    {
        CachedSacredCircle = *It;
        return *It;
    }

    return nullptr;
}
