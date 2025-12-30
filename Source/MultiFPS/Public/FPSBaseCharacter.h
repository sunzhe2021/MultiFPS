// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MultiFPSController.h"
#include "WeaponBaseServer.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "FPSBaseCharacter.generated.h"

UCLASS()
class MULTIFPS_API AFPSBaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AFPSBaseCharacter();

	UFUNCTION()
	void DelayBeginPlayCallback();

private:
#pragma region Component
	UPROPERTY(Category = Character, VisibleAnywhere, BlueprintReadOnly, meta=(AllowPrivateAccess = "true"));
	UCameraComponent* PlayerCamera;
	
	UPROPERTY(Category = Character, VisibleAnywhere, BlueprintReadOnly, meta=(AllowPrivateAccess = "true"));
	USkeletalMeshComponent* FPArmsMesh;

	UPROPERTY(Category = Character, BlueprintReadOnly, meta=(AllowPrivateAccess = "true"));
	UAnimInstance* ClientArmsAnimBP;

	UPROPERTY(Category = Character, BlueprintReadOnly, meta=(AllowPrivateAccess = "true"));
	UAnimInstance* ServerBodysAnimBP;

	UPROPERTY(BlueprintReadOnly, meta=(AllowPrivateAccess = "true"));
	AMultiFPSController* FPSPlayerController;

	UPROPERTY(EditAnywhere)
	EWeaponType TestStartWeapon;
#pragma endregion

protected:
#pragma region Engine
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
#pragma endregion

#pragma region InputEvent
	void MoveRight(float AxisValue);
	void MoveForward(float AxisValue);
	
	void JumpAction();
	void StopJumpAction();

	void LowSpeedWalkAction();
	void NormalSpeedWalkAction();
	
	void InputFirePressed();
	void InputFireReleased();

	void InputAimingPressed();
	void InputAimingReleased();

	void InputReload();
#pragma endregion

#pragma region Weapon
public:
	void EquipPrimary(AWeaponBaseServer* WeaponBaseServer);
	void EquipSecondary(AWeaponBaseServer* WeaponBaseServer);

	UFUNCTION(BlueprintImplementableEvent)
	void UpdateFPArmsBlendPose(int NewIndex);
private:
	UPROPERTY(meta=(AllowPrivateAccess = "true"), Replicated)
	EWeaponType ActiveWeapon;
	
	UPROPERTY(meta=(AllowPrivateAccess = "true"))
	AWeaponBaseServer* ServerPrimaryWeapon;

	UPROPERTY(meta=(AllowPrivateAccess = "true"))
	AWeaponBaseServer* ServerSecondaryWeapon;

	UPROPERTY(meta=(AllowPrivateAccess = "true"))
	AWeaponBaseClient* ClientPrimaryWeapon;

	UPROPERTY(meta=(AllowPrivateAccess = "true"))
	AWeaponBaseClient* ClientSecondaryWeapon;

	void StartWithKindOfWeapon();
	void PurchaseWeapon(EWeaponType WeaponType);

	AWeaponBaseClient* GetCurrentClientFPArmsWeaponActor();
	AWeaponBaseServer* GetCurrentServerTPBodysWeaponActor();
	
#pragma endregion
	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;


#pragma region NetWorking
public:
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerLowSpeedWalkAction();
	void ServerLowSpeedWalkAction_Implementation();
	bool ServerLowSpeedWalkAction_Validate();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerNormalSpeedWalkAction();
	void ServerNormalSpeedWalkAction_Implementation();
	bool ServerNormalSpeedWalkAction_Validate();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFireRifleWeapon(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	void ServerFireRifleWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	bool ServerFireRifleWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFireSniperWeapon(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	void ServerFireSniperWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	bool ServerFireSniperWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFirePistolWeapon(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	void ServerFirePistolWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	bool ServerFirePistolWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerReloadPrimary();
	void ServerReloadPrimary_Implementation();
	bool ServerReloadPrimary_Validate();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerReloadSecondary();
	void ServerReloadSecondary_Implementation();
	bool ServerReloadSecondary_Validate();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerStopFiring();
	void ServerStopFiring_Implementation();
	bool ServerStopFiring_Validate();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetAiming(bool AimingState);
	void ServerSetAiming_Implementation(bool AimingState);
	bool ServerSetAiming_Validate(bool AimingState);

	UFUNCTION(NetMulticast, Reliable, WithValidation)
	void MultiShooting();
	void MultiShooting_Implementation();
	bool MultiShooting_Validate();

	UFUNCTION(NetMulticast, Reliable, WithValidation)
	void MultiReloadAnimation();
	void MultiReloadAnimation_Implementation();
	bool MultiReloadAnimation_Validate();

	UFUNCTION(NetMulticast, Reliable, WithValidation)
	void MultiSpawnBulletHole(FVector Location, FRotator Rotation);
	void MultiSpawnBulletHole_Implementation(FVector Location, FRotator Rotation);
	bool MultiSpawnBulletHole_Validate(FVector Location, FRotator Rotation);

	UFUNCTION(Client, Reliable)
	void ClientEquipFPArmsPrimary();

	UFUNCTION(Client, Reliable)
	void ClientEquipFPArmsSecondary();

	UFUNCTION(Client, Reliable)
	void ClientFire();

	UFUNCTION(Client, Reliable)
	void ClientUpdateAmmoUI(int32 ClipCurrentAmmo, int32 GunCurrentAmmo);

	UFUNCTION(Client, Reliable)
	void ClientUpdateHealthUI(float NewHealth);

	UFUNCTION(Client, Reliable)
	void ClientRecoil();

	UFUNCTION(Client, Reliable)
	void ClientReload();

	UFUNCTION(Client, Reliable)
	void ClientAiming();

	UFUNCTION(Client, Reliable)
	void ClientEndAiming();

	UFUNCTION(Client, Reliable)
	void ClientDeathMatchDeath();
#pragma endregion

#pragma region Fire
public:
	//计时器
	FTimerHandle AutoMaticFireTimerHandle;
	void AutoMaticFire();

	//后坐力
	float NewVerticalRecoilValue;
	float OldVerticalRecoilValue;
	float VerticalRecoilValue;
	float RecoilXCoordPerShoot;
	void ResetRecoil();

	float NewHorizontalRecoilValue;
	float OldHorizontalRecoilValue;
	float HorizontalRecoilValue;
	float PistolSpreadMin = 0;
	float PistolSpreadMax = 0;
	
	//步枪射击相关
	void FireWeaponPrimary();
	void StopFirePrimary();
	void RifleLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	
	//狙击枪射击相关
	void FireWeaponSniper();
	void StopFireSniper();
	void SniperLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);

	UPROPERTY(Replicated)
	bool IsAiming;

	UPROPERTY(VisibleAnywhere, Category = "SniperUI")
	UUserWidget* WidgetScope;

	UPROPERTY(EditAnywhere, Category = "SniperUI")
	TSubclassOf<UUserWidget> SniperScopeBPClass;

	UFUNCTION()
	void DelaySniperShootCallback();
	
	//手枪射击相关
	void FireWeaponSecondary();
	void StopFireSecondary();
	void PistolLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving);
	
	UFUNCTION()
	void DelaySpreadWeaponCallback();

	//Reload
	UPROPERTY(Replicated)
	bool IsFiring;

	UPROPERTY(Replicated)
	bool IsReloading;
	
	UFUNCTION()
	void DelayPlayArmReloadCallback();

	void DamagePlayer(UPhysicalMaterial* PhysicalMaterial, AActor* DamagedActor, FVector& HitFromDirection, FHitResult& HitInfo);
	UFUNCTION()
	void OnHit(AActor* DamagedActor, float Damage, class AController* InstigatedBy, FVector HitLocation, class UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection, const class UDamageType* DamageType, AActor* DamageCauser);

	float Health;

	void DeathMatchDeath(AActor* DamagePlayer);
#pragma endregion	
};
