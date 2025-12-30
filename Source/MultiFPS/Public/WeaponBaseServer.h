// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WeaponBaseClient.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Actor.h"
#include "WeaponBaseServer.generated.h"

UENUM()
enum class EWeaponType:uint8
{
	Ak47 UMETA(DisplayName = "AK47"),
	M4A1 UMETA(DisplayName = "M4A1"),
	MP7 UMETA(DisplayName = "MP7"),
	Sniper UMETA(DisplayName = "Sniper"),
	DesertEagle UMETA(DisplayName = "DesertEagle"),
	EEND
};

UCLASS()
class MULTIFPS_API AWeaponBaseServer : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AWeaponBaseServer();
	UPROPERTY(EditAnywhere)
	EWeaponType KindOfWeapon;

	UPROPERTY(EditAnywhere)
	USkeletalMeshComponent* WeaponMesh;

	UPROPERTY(EditAnywhere)
	USphereComponent* SphereCollision;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSubclassOf<AWeaponBaseClient> ClientWeaponBaseBPClass;

	UFUNCTION()
	void  OnOtherBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void EquipWeapon();
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere)
	UParticleSystem* MuzzleFlash;

	UPROPERTY(EditAnywhere)
	USoundBase* FireSound;

	UPROPERTY(EditAnywhere)
	int32 GunCurrentAmmo;	//枪体还剩多少子弹

	UPROPERTY(EditAnywhere, Replicated)	//客户端跟着服务器改变
	int32 ClipCurrentAmmo;	//弹夹还剩多少子弹

	UPROPERTY(EditAnywhere)
	int32 MaxClipAmmo;	//弹夹容量

	UPROPERTY(EditAnywhere)
	UAnimMontage* ServerTPBodysShootAnimMontage;

	UPROPERTY(EditAnywhere)
	UAnimMontage* ServerTPBodysReloadAnimMontage;

	UPROPERTY(editAnywhere)
	float BulletDistance;

	UPROPERTY(editAnywhere)
	UMaterialInterface* BulletDecalMaterial;

	UPROPERTY(editAnywhere)
	float BaseDamege;

	UPROPERTY(editAnywhere)
	bool IsAutomatic;

	UPROPERTY(EditAnywhere)
	float AutoMaticFireRate;

	UPROPERTY(EditAnywhere)
	UCurveFloat* VerticalRecoilCurve;

	UPROPERTY(EditAnywhere)
	UCurveFloat* HorizontalRecoilCurve;

	UPROPERTY(EditAnywhere)
	float MovingFireRandomRange;

	UPROPERTY(EditAnywhere, Category = "SpreadWeaponData")
	float SpreadWeaponCallBackRate;
	
	UPROPERTY(EditAnywhere, Category = "SpreadWeaponData")
	float SpreadWeaponMinIndex; 

	UPROPERTY(EditAnywhere, Category = "SpreadWeaponData")
	float SpreadWeaponMaxIndex; 

	UFUNCTION(NetMulticast, Reliable, WithValidation)
	void MultiShootingEffect();
	void MultiShootingEffect_Implementation();
	bool MultiShootingEffect_Validate();
};
