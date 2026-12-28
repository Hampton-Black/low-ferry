#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
struct FInputActionValue;

/** Haldane. Walks, looks, and can be seen from behind or through his own eyes. */
UCLASS()
class ALFPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALFPlayerCharacter();

	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	bool IsFirstPerson() const { return bFirstPerson; }
	void SetFirstPerson(bool bInFirstPerson);

	/** Where the player is looking from, and the direction of aim. */
	void GetAim(FVector& OutOrigin, FVector& OutDirection) const;

	/** Where a bullet leaves the gun. */
	FVector GetMuzzleLocation() const;

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnToggleCamera();
	void BuildFigure();

	UPROPERTY()
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY()
	TObjectPtr<UCameraComponent> ThirdPersonCamera;

	UPROPERTY()
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY()
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY()
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY()
	TObjectPtr<UInputAction> CameraAction;

	/** The blocky body, hidden from the player's own first-person view. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> FigureParts;

	bool bFirstPerson = false;
	float LookSensitivity = 1.0f;
};
