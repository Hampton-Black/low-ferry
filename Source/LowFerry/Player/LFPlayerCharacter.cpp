#include "Player/LFPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "World/LFShapeKit.h"

ALFPlayerCharacter::ALFPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	OverrideInputComponentClass = UEnhancedInputComponent::StaticClass();

	GetCapsuleComponent()->InitCapsuleSize(38.0f, 92.0f);

	// The body turns with the camera, so the gun always points where the player looks.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = 420.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 320.0f;
	CameraBoom->SocketOffset = FVector(0.0, 70.0, 70.0);
	CameraBoom->bUsePawnControlRotation = true;

	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
	ThirdPersonCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(RootComponent);
	FirstPersonCamera->SetRelativeLocation(FVector(10.0, 0.0, 68.0));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetAutoActivate(false);
}

void ALFPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	BuildFigure();
	SetFirstPerson(false);
}

void ALFPlayerCharacter::BuildFigure()
{
	const FLinearColor Coat(0.16f, 0.13f, 0.11f);
	const FLinearColor Skin(0.62f, 0.46f, 0.36f);

	auto AddPart = [this](ELFShape Shape, const FVector& Center, const FVector& Size, const FLinearColor& Color)
	{
		FLFShapeParams Params;
		Params.Shape = Shape;
		Params.Center = Center;
		Params.Size = Size;
		Params.Color = Color;
		Params.bCollide = false;
		Params.bRelative = true;
		if (UStaticMeshComponent* Part = LFShapeKit::AddShape(this, Params, GetCapsuleComponent()))
		{
			FigureParts.Add(Part);
		}
	};

	AddPart(ELFShape::Box, FVector(0.0, 0.0, -45.0), FVector(26.0, 40.0, 90.0), Coat);      // legs
	AddPart(ELFShape::Box, FVector(0.0, 0.0, 28.0), FVector(30.0, 52.0, 60.0), Coat);       // coat
	AddPart(ELFShape::Sphere, FVector(0.0, 0.0, 74.0), FVector(26.0, 26.0, 28.0), Skin);    // head
	AddPart(ELFShape::Cylinder, FVector(0.0, 0.0, 88.0), FVector(58.0, 58.0, 4.0), Coat);   // hat brim
	AddPart(ELFShape::Cylinder, FVector(0.0, 0.0, 96.0), FVector(28.0, 28.0, 16.0), Coat);  // hat crown
	AddPart(ELFShape::Box, FVector(34.0, 26.0, 30.0), FVector(34.0, 6.0, 9.0), FLinearColor(0.05f, 0.05f, 0.06f)); // gun
}

void ALFPlayerCharacter::SetFirstPerson(bool bInFirstPerson)
{
	bFirstPerson = bInFirstPerson;
	FirstPersonCamera->SetActive(bFirstPerson);
	ThirdPersonCamera->SetActive(!bFirstPerson);
	for (UStaticMeshComponent* Part : FigureParts)
	{
		if (Part)
		{
			Part->SetOwnerNoSee(bFirstPerson);
		}
	}
}

void ALFPlayerCharacter::GetAim(FVector& OutOrigin, FVector& OutDirection) const
{
	const UCameraComponent* Camera = bFirstPerson ? FirstPersonCamera.Get() : ThirdPersonCamera.Get();
	OutOrigin = Camera->GetComponentLocation();
	OutDirection = GetControlRotation().Vector();
}

FVector ALFPlayerCharacter::GetMuzzleLocation() const
{
	return GetActorLocation() + GetActorRotation().RotateVector(FVector(55.0, 26.0, 30.0));
}

void ALFPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	CameraAction = MakeAction(TEXT("IA_Camera"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LowFerry"));
	// MapKey returns a reference into an array: use it at once, never keep it across another MapKey.
	MappingContext->MapKey(MoveAction, EKeys::D);
	MappingContext->MapKey(MoveAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
	MappingContext->MapKey(MoveAction, EKeys::W).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));
	{
		FEnhancedActionKeyMapping& Back = MappingContext->MapKey(MoveAction, EKeys::S);
		Back.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));
		Back.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
	}
	{
		// The legacy pitch scale is negative, so mouse-up has to be flipped to look up.
		UInputModifierNegate* FlipY = NewObject<UInputModifierNegate>(MappingContext);
		FlipY->bX = false;
		FlipY->bY = true;
		FlipY->bZ = false;
		MappingContext->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(FlipY);
	}
	MappingContext->MapKey(CameraAction, EKeys::V);

	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
			{
				Subsystem->AddMappingContext(MappingContext, 0);
			}
		}
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!ensureMsgf(Input, TEXT("Enhanced Input is not active: check Config/DefaultInput.ini")))
	{
		return;
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALFPlayerCharacter::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALFPlayerCharacter::OnLook);
	Input->BindAction(CameraAction, ETriggerEvent::Started, this, &ALFPlayerCharacter::OnToggleCamera);
}

void ALFPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator Yaw(0.0, GetControlRotation().Yaw, 0.0);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
}

void ALFPlayerCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X * LookSensitivity);
	AddControllerPitchInput(Axis.Y * LookSensitivity);
}

void ALFPlayerCharacter::OnToggleCamera()
{
	SetFirstPerson(!bFirstPerson);
}
