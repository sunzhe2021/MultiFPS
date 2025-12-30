// Fill out your copyright notice in the Description page of Project Settings.
#include "MultiFPS/Public/FPSBaseCharacter.h"

#include <vector>
#include <vector>

#include "Blueprint/UserWidget.h"
#include "Components/DecalComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Net/UnrealNetwork.h"

// Sets default values
AFPSBaseCharacter::AFPSBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

#pragma region Component
	PlayerCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("PlayerCamera"));
	if (PlayerCamera)
	{
		PlayerCamera->SetupAttachment(RootComponent);
		PlayerCamera->bUsePawnControlRotation = true;
	}

	FPArmsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArmsMesh"));
	if (FPArmsMesh)
	{
		FPArmsMesh->SetupAttachment(PlayerCamera);
		FPArmsMesh->SetOnlyOwnerSee(true);
	}

	GetMesh()->SetOwnerNoSee(true);

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetMesh()->SetCollisionObjectType(ECC_Pawn);

	
#pragma endregion
}

void AFPSBaseCharacter::DelayBeginPlayCallback()
{
	FPSPlayerController = Cast<AMultiFPSController>(GetController());
	if (FPSPlayerController)
	{
		FPSPlayerController->CreatePlayerUI();
	}
	else
	{
		FLatentActionInfo ActionInfo;
		ActionInfo.CallbackTarget = this;
		ActionInfo.ExecutionFunction = TEXT("DelayBeginPlayCallback");
		ActionInfo.UUID = FMath::Rand();
		ActionInfo.Linkage = 0;				//默认值-1，不能传-1
		UKismetSystemLibrary::Delay(this, 0.5, ActionInfo);
	}
}

#pragma region Engine
// Called when the game starts or when spawned
void AFPSBaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	Health = 100;
	IsFiring = false;
	IsReloading = false;
	IsAiming = false;

	OnTakePointDamage.AddDynamic(this, &AFPSBaseCharacter::OnHit);

	ClientArmsAnimBP = FPArmsMesh->GetAnimInstance();
	ServerBodysAnimBP = GetMesh()->GetAnimInstance();

	FPSPlayerController = Cast<AMultiFPSController>(GetController());
	if (FPSPlayerController)
	{
		FPSPlayerController->CreatePlayerUI();
	}
	else
	{
		FLatentActionInfo ActionInfo;
		ActionInfo.CallbackTarget = this;
		ActionInfo.ExecutionFunction = TEXT("DelayBeginPlayCallback");
		ActionInfo.UUID = FMath::Rand();
		ActionInfo.Linkage = 0;				//默认值-1，不能传-1
		UKismetSystemLibrary::Delay(this, 0.5, ActionInfo);
	}
	StartWithKindOfWeapon();
}

void AFPSBaseCharacter::GetLifetimeReplicatedProps( TArray<FLifetimeProperty> & OutLifetimeProps ) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSBaseCharacter, IsFiring, COND_None);
	DOREPLIFETIME_CONDITION(AFPSBaseCharacter, IsReloading, COND_None);
	DOREPLIFETIME_CONDITION(AFPSBaseCharacter, IsAiming, COND_None);
	DOREPLIFETIME_CONDITION(AFPSBaseCharacter, ActiveWeapon, COND_None);
}

// Called every frame
void AFPSBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AFPSBaseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AFPSBaseCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AFPSBaseCharacter::MoveForward);

	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AFPSBaseCharacter::AddControllerYawInput);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AFPSBaseCharacter::AddControllerPitchInput);

	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AFPSBaseCharacter::JumpAction);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &AFPSBaseCharacter::StopJumpAction);

	PlayerInputComponent->BindAction(TEXT("LowSpeedWalk"), IE_Pressed, this, &AFPSBaseCharacter::LowSpeedWalkAction);
	PlayerInputComponent->BindAction(TEXT("LowSpeedWalk"), IE_Released, this, &AFPSBaseCharacter::NormalSpeedWalkAction);

	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &AFPSBaseCharacter::InputFirePressed);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &AFPSBaseCharacter::InputFireReleased);

	PlayerInputComponent->BindAction(TEXT("Aiming"), IE_Pressed, this, &AFPSBaseCharacter::InputAimingPressed);
	PlayerInputComponent->BindAction(TEXT("Aiming"), IE_Released, this, &AFPSBaseCharacter::InputAimingReleased);

	PlayerInputComponent->BindAction(TEXT("Reload"), IE_Pressed, this, &AFPSBaseCharacter::InputReload);
}
#pragma endregion

#pragma region NetWorking
void AFPSBaseCharacter::ServerLowSpeedWalkAction_Implementation()
{
	GetCharacterMovement()->MaxWalkSpeed= 300.0f;
}

bool AFPSBaseCharacter::ServerLowSpeedWalkAction_Validate()
{
	return true;
}

void AFPSBaseCharacter::ServerNormalSpeedWalkAction_Implementation()
{
	GetCharacterMovement()->MaxWalkSpeed= 600.0f;
}

bool AFPSBaseCharacter::ServerNormalSpeedWalkAction_Validate()
{
	return true;
}

void AFPSBaseCharacter::ServerFireRifleWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	if (ServerPrimaryWeapon)
	{
		//多播
		ServerPrimaryWeapon->MultiShootingEffect();
		ServerPrimaryWeapon->ClipCurrentAmmo -= 1;

		//多播（播放身体射击动画蒙太奇）
		MultiShooting();
		
		//客户端更新UI
		ClientUpdateAmmoUI(ServerPrimaryWeapon->ClipCurrentAmmo, ServerPrimaryWeapon->GunCurrentAmmo);
	}

	IsFiring = true;
	//射线检测
	RifleLineTrace(CameraLocation, CameraRotation, IsMoving);
	
	
	//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("ServerPrimaryWeapon->ClipCurrentAmmo: %d"), ServerPrimaryWeapon->ClipCurrentAmmo));
}

bool AFPSBaseCharacter::ServerFireRifleWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	return true;
}

void AFPSBaseCharacter::ServerFireSniperWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	if (ServerPrimaryWeapon)
	{
		//多播
		ServerPrimaryWeapon->MultiShootingEffect();
		ServerPrimaryWeapon->ClipCurrentAmmo -= 1;

		//多播（播放身体射击动画蒙太奇）
		MultiShooting();
		
		//客户端更新UI
		ClientUpdateAmmoUI(ServerPrimaryWeapon->ClipCurrentAmmo, ServerPrimaryWeapon->GunCurrentAmmo);
	}
	if (ClientPrimaryWeapon)
	{
		FLatentActionInfo ActionInfo;
		ActionInfo.CallbackTarget = this;
		ActionInfo.ExecutionFunction = TEXT("DelaySniperShootCallback");
		ActionInfo.UUID = FMath::Rand();
		ActionInfo.Linkage = 0;				//默认值-1，不能传-1
		UKismetSystemLibrary::Delay(this, ClientPrimaryWeapon->ClientArmsFireAnimMontage->GetPlayLength(),ActionInfo);
	}

	IsFiring = true;
	//射线检测
	SniperLineTrace(CameraLocation, CameraRotation, IsMoving);
}

bool AFPSBaseCharacter::ServerFireSniperWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	return true;
}

void AFPSBaseCharacter::ServerFirePistolWeapon_Implementation(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	if (ServerSecondaryWeapon)
	{
		FLatentActionInfo ActionInfo;
		ActionInfo.CallbackTarget = this;
		ActionInfo.ExecutionFunction = TEXT("DelaySpreadWeaponCallback");
		ActionInfo.UUID = FMath::Rand();
		ActionInfo.Linkage = 0;				//默认值-1，不能传-1
		UKismetSystemLibrary::Delay(this, ServerSecondaryWeapon->SpreadWeaponCallBackRate,ActionInfo);
		//多播
		ServerSecondaryWeapon->MultiShootingEffect();
		ServerSecondaryWeapon->ClipCurrentAmmo -= 1;

		//多播（播放身体射击动画蒙太奇）
		MultiShooting();
		
		//客户端更新UI
		ClientUpdateAmmoUI(ServerSecondaryWeapon->ClipCurrentAmmo, ServerSecondaryWeapon->GunCurrentAmmo);
	}

	IsFiring = true;
	//射线检测
	PistolLineTrace(CameraLocation, CameraRotation, IsMoving);
}

bool AFPSBaseCharacter::ServerFirePistolWeapon_Validate(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	return true;
}

void AFPSBaseCharacter::ServerReloadPrimary_Implementation()
{
	//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("ServerReloadPrimary_Implementation.")));
	if (ServerPrimaryWeapon)
	{
		if (ServerPrimaryWeapon->GunCurrentAmmo > 0 && ServerPrimaryWeapon->ClipCurrentAmmo < ServerPrimaryWeapon->MaxClipAmmo)
		{
			//客户端手臂播放动画，服务器多播、数据更新、UI更新
			ClientReload();
			MultiReloadAnimation();
			IsReloading = true;
			if (ClientPrimaryWeapon)
			{
				FLatentActionInfo ActionInfo;
				ActionInfo.CallbackTarget = this;
				ActionInfo.ExecutionFunction = TEXT("DelayPlayArmReloadCallback");
				ActionInfo.UUID = FMath::Rand();
				ActionInfo.Linkage = 0;				//默认值-1，不能传-1
				UKismetSystemLibrary::Delay(this, ClientPrimaryWeapon->ClientArmsReloadAnimMontage->GetPlayLength(), ActionInfo);
			}
		}
	}
	
}

bool AFPSBaseCharacter::ServerReloadPrimary_Validate()
{
	return true;
}

void AFPSBaseCharacter::ServerReloadSecondary_Implementation()
{
	//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("ServerReloadPrimary_Implementation.")));
	if (ServerSecondaryWeapon)
	{
		if (ServerSecondaryWeapon->GunCurrentAmmo > 0 && ServerSecondaryWeapon->ClipCurrentAmmo < ServerSecondaryWeapon->MaxClipAmmo)
		{
			//客户端手臂播放动画，服务器多播、数据更新、UI更新
			ClientReload();
			MultiReloadAnimation();
			IsReloading = true;
			if (ClientSecondaryWeapon)
			{
				FLatentActionInfo ActionInfo;
				ActionInfo.CallbackTarget = this;
				ActionInfo.ExecutionFunction = TEXT("DelayPlayArmReloadCallback");
				ActionInfo.UUID = FMath::Rand();
				ActionInfo.Linkage = 0;				//默认值-1，不能传-1
				UKismetSystemLibrary::Delay(this, ClientSecondaryWeapon->ClientArmsReloadAnimMontage->GetPlayLength(), ActionInfo);
			}
		}
	}
}

bool AFPSBaseCharacter::ServerReloadSecondary_Validate()
{
	return true;
}

void AFPSBaseCharacter::ServerStopFiring_Implementation()
{
	IsFiring = false;
}

bool AFPSBaseCharacter::ServerStopFiring_Validate()
{
	return true;
}

void AFPSBaseCharacter::ServerSetAiming_Implementation(bool AimingState)
{
	IsAiming = AimingState;
}

bool AFPSBaseCharacter::ServerSetAiming_Validate(bool AimingState)
{
	return true;
}

void AFPSBaseCharacter::MultiShooting_Implementation()
{
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (ServerBodysAnimBP)
	{
		if (CurrentServerWeapon)
		{
			ServerBodysAnimBP->Montage_Play(CurrentServerWeapon->ServerTPBodysShootAnimMontage);
		}
	}
}

bool AFPSBaseCharacter::MultiShooting_Validate()
{
	return true;
}

void AFPSBaseCharacter::MultiReloadAnimation_Implementation()
{
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (ServerBodysAnimBP)
	{
		if (CurrentServerWeapon)
		{
			ServerBodysAnimBP->Montage_Play(CurrentServerWeapon->ServerTPBodysReloadAnimMontage);
		}
	}
}

bool AFPSBaseCharacter::MultiReloadAnimation_Validate()
{
	return true;
}

void AFPSBaseCharacter::MultiSpawnBulletHole_Implementation(FVector Location, FRotator Rotation)
{
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (CurrentServerWeapon)
	{
		UDecalComponent* Decal =  UGameplayStatics::SpawnDecalAtLocation(GetWorld(), CurrentServerWeapon->BulletDecalMaterial, FVector(8, 8, 8), Location, Rotation, 10.f);
		if (Decal)
		{
			Decal->SetFadeScreenSize(0.001);
		}
	}
}

bool AFPSBaseCharacter::MultiSpawnBulletHole_Validate(FVector Location, FRotator Rotation)
{
	return true;
}

void AFPSBaseCharacter::ClientEquipFPArmsSecondary_Implementation()
{
	if (ServerSecondaryWeapon)
	{
		if (ClientSecondaryWeapon)
		{
			
		}
		else
		{
			FActorSpawnParameters SpawnInfo;
			SpawnInfo.Owner = this;
			SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ClientSecondaryWeapon = GetWorld()->SpawnActor<AWeaponBaseClient>(ServerSecondaryWeapon->ClientWeaponBaseBPClass, GetActorTransform(), SpawnInfo);

			//不同武器的socket不一样
			FName WeaponSocketName = TEXT("WeaponSocket");
			ClientSecondaryWeapon->K2_AttachToComponent(FPArmsMesh, WeaponSocketName, EAttachmentRule::SnapToTarget,
				EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true);

			ClientUpdateAmmoUI(ServerSecondaryWeapon->ClipCurrentAmmo, ServerSecondaryWeapon->GunCurrentAmmo);

			//手臂动画混合
			if (ClientSecondaryWeapon)
			{
				UpdateFPArmsBlendPose(ClientSecondaryWeapon->FPArmsBlendPose);
			}
		}
	}
}

void AFPSBaseCharacter::ClientEquipFPArmsPrimary_Implementation()
{
	if (ServerPrimaryWeapon)
	{
		if (ClientPrimaryWeapon)
		{
			
		}
		else
		{
			FActorSpawnParameters SpawnInfo;
			SpawnInfo.Owner = this;
			SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ClientPrimaryWeapon = GetWorld()->SpawnActor<AWeaponBaseClient>(ServerPrimaryWeapon->ClientWeaponBaseBPClass, GetActorTransform(), SpawnInfo);

			//不同武器的socket不一样
			FName WeaponSocketName = TEXT("WeaponSocket");
			if (ActiveWeapon == EWeaponType::M4A1)
			{
				WeaponSocketName = TEXT("M4A1_Socket");
			}
			else if (ActiveWeapon == EWeaponType::Sniper)
			{
				WeaponSocketName = TEXT("AWP_Socket");
			}
			ClientPrimaryWeapon->K2_AttachToComponent(FPArmsMesh, WeaponSocketName, EAttachmentRule::SnapToTarget,
				EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true);

			ClientUpdateAmmoUI(ServerPrimaryWeapon->ClipCurrentAmmo, ServerPrimaryWeapon->GunCurrentAmmo);

			//手臂动画混合
			if (ClientPrimaryWeapon)
			{
				UpdateFPArmsBlendPose(ClientPrimaryWeapon->FPArmsBlendPose);
			}
		}
	}
}

void AFPSBaseCharacter::ClientFire_Implementation()
{
	
	AWeaponBaseClient* CurrentClientWeapon = GetCurrentClientFPArmsWeaponActor();
	if (CurrentClientWeapon)
	{
		//枪体射击动画
		CurrentClientWeapon->PlayShootAnimation();
		
		//手臂播放动画蒙太奇
		UAnimMontage* ClientArmsFireMontage = CurrentClientWeapon->ClientArmsFireAnimMontage;
		ClientArmsAnimBP->Montage_SetPlayRate(ClientArmsFireMontage, 1);
		ClientArmsAnimBP->Montage_Play(ClientArmsFireMontage);

		//播放射击声效和闪光粒子效果
		CurrentClientWeapon->DisplayWeaponEffect();
		
		AMultiFPSController* MultiFPSController = Cast<AMultiFPSController>(GetController());
		if (MultiFPSController)
		{
			//镜头抖动
			MultiFPSController->PlayerCameraShake(CurrentClientWeapon->CameraShakeClass);
		
			//十字线扩散动画
			MultiFPSController->DoCrosshairRecoil();
		}
		

		
	}

	
}
#pragma endregion

#pragma region InputEvent
void AFPSBaseCharacter::MoveRight(float AxisValue)
{
	AddMovementInput(GetActorRightVector(), AxisValue, false);
}

void AFPSBaseCharacter::MoveForward(float AxisValue)
{
	AddMovementInput(GetActorForwardVector(), AxisValue, false);
}

void AFPSBaseCharacter::JumpAction()
{
	Jump();
}

void AFPSBaseCharacter::StopJumpAction()
{
	StopJumping();
}

void AFPSBaseCharacter::LowSpeedWalkAction()
{
	GetCharacterMovement()->MaxWalkSpeed= 300.0f;
	ServerLowSpeedWalkAction();
}

void AFPSBaseCharacter::NormalSpeedWalkAction()
{
	GetCharacterMovement()->MaxWalkSpeed= 600.0f;
	ServerNormalSpeedWalkAction();
}

void AFPSBaseCharacter::InputFirePressed()
{
	switch (ActiveWeapon)
	{
		case EWeaponType::Ak47:
			{
				FireWeaponPrimary();
			}
			break;
		case EWeaponType::M4A1:
			{
				FireWeaponPrimary();
			}
			break;
		case EWeaponType::MP7:
			{
				FireWeaponPrimary();
			}
			break;
		case EWeaponType::DesertEagle:
			{
				FireWeaponSecondary();
			}
			break;
		case EWeaponType::Sniper:
			{
				FireWeaponSniper();
			}
			break;
	}
}

void AFPSBaseCharacter::InputFireReleased()
{
	switch (ActiveWeapon)
	{
		case EWeaponType::Ak47:
			{
				StopFirePrimary();
			}
			break;
		case EWeaponType::M4A1:
			{
				StopFirePrimary();
			}
			break;
		case EWeaponType::MP7:
			{
				StopFirePrimary();
			}
			break;
		case EWeaponType::DesertEagle:
			{
				StopFireSecondary();
			}
			break;
		case EWeaponType::Sniper:
			{
				StopFireSniper();
			}
			break;
	}
}

void AFPSBaseCharacter::InputAimingPressed()
{
	//瞄准镜UI，关闭枪体可见性，摄像头可见距离拉远
	if (ActiveWeapon == EWeaponType::Sniper)
	{
		ServerSetAiming(true);
		ClientAiming();
	}
}

void AFPSBaseCharacter::InputAimingReleased()
{
	//删除UI，开启枪体可见性，摄像头可见距离恢复
	if (ActiveWeapon == EWeaponType::Sniper)
	{
		ServerSetAiming(false);
		ClientEndAiming();
	}
}

void AFPSBaseCharacter::InputReload()
{
	if (!IsReloading)
	{
		if (!IsFiring)
		{
			switch (ActiveWeapon)
			{
				case EWeaponType::Ak47:
					{
						ServerReloadPrimary();
					}
					break;
				case EWeaponType::M4A1:
					{
						ServerReloadPrimary();
					}
					break;
				case EWeaponType::MP7:
					{
						ServerReloadPrimary();
					}
					break;
				case EWeaponType::DesertEagle:
					{
						ServerReloadSecondary();
					}
					break;
				case EWeaponType::Sniper:
					{
						ServerReloadPrimary();
					}
					break;
				default:
					{
						
					}
			}
		}
	}
}
#pragma endregion

#pragma region Weapon
void AFPSBaseCharacter:: EquipPrimary(AWeaponBaseServer* WeaponBaseServer)
{
	if (ServerPrimaryWeapon)
	{
		
	}
	else
	{
		ServerPrimaryWeapon = WeaponBaseServer;
		ServerPrimaryWeapon->SetOwner(this);
		ServerPrimaryWeapon->K2_AttachToComponent(GetMesh(), TEXT("Weapon_Rifle"), EAttachmentRule::SnapToTarget,
			EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true);
		ActiveWeapon = ServerPrimaryWeapon->KindOfWeapon;
		ClientEquipFPArmsPrimary();
	}
}

void AFPSBaseCharacter::EquipSecondary(AWeaponBaseServer* WeaponBaseServer)
{
	if (ServerSecondaryWeapon)
	{
		
	}
	else
	{
		ServerSecondaryWeapon = WeaponBaseServer;
		ServerSecondaryWeapon->SetOwner(this);
		ServerSecondaryWeapon->K2_AttachToComponent(GetMesh(), TEXT("Weapon_Rifle"), EAttachmentRule::SnapToTarget,
			EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true);
		ActiveWeapon = ServerSecondaryWeapon->KindOfWeapon;
		ClientEquipFPArmsSecondary();
	}
}

void AFPSBaseCharacter::StartWithKindOfWeapon()
{
	if (HasAuthority())
	{
		PurchaseWeapon(static_cast<EWeaponType>(UKismetMathLibrary::RandomIntegerInRange(0, static_cast<int8>(EWeaponType::EEND) - 1)));
	}
}

void AFPSBaseCharacter::PurchaseWeapon(EWeaponType WeaponType)
{
	FActorSpawnParameters SpawnInfo;
	SpawnInfo.Owner = this;
	SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	switch (WeaponType)
	{
		case EWeaponType::Ak47:
			{
				UClass* BlueprintVar = StaticLoadClass(AWeaponBaseServer::StaticClass(), nullptr, TEXT("/Script/Engine.Blueprint'/Game/Blueprint/Weapon/AK47/ServerBP_AK47.ServerBP_AK47_C'"));
				AWeaponBaseServer* ServerWeapon = GetWorld()->SpawnActor<AWeaponBaseServer>(BlueprintVar, GetActorTransform(), SpawnInfo);
				ServerWeapon->EquipWeapon();
				EquipPrimary(ServerWeapon);
			}
			break;
		case EWeaponType::M4A1:
			{
				UClass* BlueprintVar = StaticLoadClass(AWeaponBaseServer::StaticClass(), nullptr, TEXT("/Script/Engine.Blueprint'/Game/Blueprint/Weapon/M4A1/ServerBP_M4A1.ServerBP_M4A1_C'"));
				AWeaponBaseServer* ServerWeapon = GetWorld()->SpawnActor<AWeaponBaseServer>(BlueprintVar, GetActorTransform(), SpawnInfo);
				ServerWeapon->EquipWeapon();
				EquipPrimary(ServerWeapon);
			}
			break;
		case EWeaponType::MP7:
			{
				UClass* BlueprintVar = StaticLoadClass(AWeaponBaseServer::StaticClass(), nullptr, TEXT("/Script/Engine.Blueprint'/Game/Blueprint/Weapon/MP7/ServerBP_MP7.ServerBP_MP7_C'"));
				AWeaponBaseServer* ServerWeapon = GetWorld()->SpawnActor<AWeaponBaseServer>(BlueprintVar, GetActorTransform(), SpawnInfo);
				ServerWeapon->EquipWeapon();
				EquipPrimary(ServerWeapon);
			}
			break;
		case EWeaponType::DesertEagle:
			{
				UClass* BlueprintVar = StaticLoadClass(AWeaponBaseServer::StaticClass(), nullptr, TEXT("/Script/Engine.Blueprint'/Game/Blueprint/Weapon/DesertEagle/ServerBP_DesertEagle.ServerBP_DesertEagle_C'"));
				AWeaponBaseServer* ServerWeapon = GetWorld()->SpawnActor<AWeaponBaseServer>(BlueprintVar, GetActorTransform(), SpawnInfo);
				ServerWeapon->EquipWeapon();
				EquipSecondary(ServerWeapon);
			}
			break;
		case EWeaponType::Sniper:
			{
				UClass* BlueprintVar = StaticLoadClass(AWeaponBaseServer::StaticClass(), nullptr, TEXT("/Script/Engine.Blueprint'/Game/Blueprint/Weapon/Sniper/ServerBP_Sniper.ServerBP_Sniper_C'"));
				AWeaponBaseServer* ServerWeapon = GetWorld()->SpawnActor<AWeaponBaseServer>(BlueprintVar, GetActorTransform(), SpawnInfo);
				ServerWeapon->EquipWeapon();
				EquipPrimary(ServerWeapon);
			}
			break;
		default:
			{
				
			}
	}
}

AWeaponBaseClient* AFPSBaseCharacter::GetCurrentClientFPArmsWeaponActor()
{
	switch (ActiveWeapon)
	{
		case EWeaponType::Ak47:
			{
				return ClientPrimaryWeapon;
			}
			break;
		case EWeaponType::M4A1:
			{
				return ClientPrimaryWeapon;
			}
			break;
		case EWeaponType::MP7:
			{
				return ClientPrimaryWeapon;
			}
			break;
		case EWeaponType::DesertEagle:
			{
				return ClientSecondaryWeapon;
			}
			break;
		case EWeaponType::Sniper:
			{
				return ClientPrimaryWeapon;
			}
			break;
	}
	return nullptr;
}

AWeaponBaseServer* AFPSBaseCharacter::GetCurrentServerTPBodysWeaponActor()
{
	switch (ActiveWeapon)
	{
		case EWeaponType::Ak47:
			{
				return ServerPrimaryWeapon;
			}
			break;
		case EWeaponType::M4A1:
			{
				return ServerPrimaryWeapon;
			}
			break;
		case EWeaponType::MP7:
			{
				return ServerPrimaryWeapon;
			}
			break;
		case EWeaponType::DesertEagle:
			{
				return ServerSecondaryWeapon;
			}
			break;
		case EWeaponType::Sniper:
			{
				return ServerPrimaryWeapon;
			}
			break;
	}
	return nullptr;
}
#pragma endregion

#pragma region Fire
void AFPSBaseCharacter::ClientUpdateAmmoUI_Implementation(int32 ClipCurrentAmmo, int32 GunCurrentAmmo)
{
	if (FPSPlayerController)
	{
		FPSPlayerController->UpdateAmmoUI(ClipCurrentAmmo, GunCurrentAmmo);
	}
}

void AFPSBaseCharacter::ClientUpdateHealthUI_Implementation(float NewHealth)
{
	if (FPSPlayerController)
	{
		FPSPlayerController->UpdateHealthUI(NewHealth);
	}
}

void AFPSBaseCharacter::ClientRecoil_Implementation()
{
	UCurveFloat* VerticalRecoilCurve = nullptr;
	UCurveFloat* HorizontalRecoilCurve = nullptr;
	if (ServerPrimaryWeapon)
	{
		VerticalRecoilCurve = ServerPrimaryWeapon->VerticalRecoilCurve;
		HorizontalRecoilCurve = ServerPrimaryWeapon->HorizontalRecoilCurve;
	}
	RecoilXCoordPerShoot += 0.1;
	if (VerticalRecoilCurve)
	{
		NewVerticalRecoilValue = VerticalRecoilCurve->GetFloatValue(RecoilXCoordPerShoot);
	}
	if (HorizontalRecoilCurve)
	{
		NewHorizontalRecoilValue = HorizontalRecoilCurve->GetFloatValue(RecoilXCoordPerShoot);
	}
	VerticalRecoilValue = NewVerticalRecoilValue - OldVerticalRecoilValue;
	HorizontalRecoilValue = NewHorizontalRecoilValue - OldHorizontalRecoilValue;
	OldVerticalRecoilValue = NewVerticalRecoilValue;
	OldHorizontalRecoilValue = NewHorizontalRecoilValue;
	if (FPSPlayerController)
	{
		FRotator ControllerRotator = FPSPlayerController->GetControlRotation();
		FPSPlayerController->SetControlRotation(FRotator(ControllerRotator.Pitch + VerticalRecoilValue, ControllerRotator.Yaw + HorizontalRecoilValue, ControllerRotator.Roll));
	}
	
}

void AFPSBaseCharacter::ClientReload_Implementation()
{
	AWeaponBaseClient* CurrentClientWeapon = GetCurrentClientFPArmsWeaponActor();
	if (CurrentClientWeapon)
	{
		UAnimMontage* ClientArmsReloadMontage = CurrentClientWeapon->ClientArmsReloadAnimMontage;
		ClientArmsAnimBP->Montage_Play(ClientArmsReloadMontage);
		CurrentClientWeapon->PlayReloadAnimation();
	}
}

void AFPSBaseCharacter::ClientAiming_Implementation()
{
	if (FPArmsMesh)
	{
		FPArmsMesh->SetHiddenInGame(true);
	}
	if (ClientPrimaryWeapon)
	{
		ClientPrimaryWeapon->SetActorHiddenInGame(true);
		if (PlayerCamera)
		{
			PlayerCamera->SetFieldOfView(ClientPrimaryWeapon->FieldOfAimingView);
		}
	}
	WidgetScope = CreateWidget<UUserWidget>(GetWorld(), SniperScopeBPClass);
	WidgetScope->AddToViewport();
}

void AFPSBaseCharacter::ClientEndAiming_Implementation()
{
	if (FPArmsMesh)
	{
		FPArmsMesh->SetHiddenInGame(false);
	}
	if (ClientPrimaryWeapon)
	{
		ClientPrimaryWeapon->SetActorHiddenInGame(false);
		if (PlayerCamera)
		{
			PlayerCamera->SetFieldOfView(90);
		}
	}
	if (WidgetScope)
	{
		WidgetScope->RemoveFromParent();
	}
}

void AFPSBaseCharacter::ClientDeathMatchDeath_Implementation()
{
	AWeaponBaseClient* CurrentClientWeapon = GetCurrentClientFPArmsWeaponActor();
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (CurrentClientWeapon)
	{
		CurrentClientWeapon->Destroy();
	}
}

void AFPSBaseCharacter::AutoMaticFire()
{
	if (ServerPrimaryWeapon->ClipCurrentAmmo > 0)
	{
		//（服务端）减少弹药、射线检测、伤害应用、弹孔生成
		if (UKismetMathLibrary::VSize(GetVelocity()) > 0.1f)
		{
			ServerFireRifleWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), true);
		}
		else
		{
			ServerFireRifleWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), false);
		}
		//（客户端）枪体动画、手臂动画、声效、屏幕抖动、后坐力、枪口闪光粒子、连击、瞄准UI
		ClientFire();
		ClientRecoil();
	}
	else
	{
		StopFireSecondary();
	}
}

void AFPSBaseCharacter::ResetRecoil()
{
	NewVerticalRecoilValue = 0;
	OldVerticalRecoilValue = 0;
	VerticalRecoilValue = 0;
	RecoilXCoordPerShoot = 0;
}

void AFPSBaseCharacter::FireWeaponPrimary()
{
	//判断弹药是否足够
	if (ServerPrimaryWeapon->ClipCurrentAmmo > 0 && !IsReloading)
	{
		//（服务端）减少弹药、射线检测、伤害应用、弹孔生成
		if (UKismetMathLibrary::VSize(GetVelocity()) > 0.1f)
		{
			ServerFireRifleWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), true);
		}
		else
		{
			ServerFireRifleWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), false);
		}
		
		//（客户端）枪体动画、手臂动画、声效、屏幕抖动、后坐力、枪口闪光粒子、连击、瞄准UI
		ClientFire();

		ClientRecoil();

		//开启计时器
		if (ServerPrimaryWeapon->IsAutomatic)
		{
			GetWorldTimerManager().SetTimer(AutoMaticFireTimerHandle, this, &AFPSBaseCharacter::AutoMaticFire, ServerPrimaryWeapon->AutoMaticFireRate, true);
		}
		
		//连击系统开发
		//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("ServerPrimaryWeapon->ClipCurrentAmmo: %d"), ServerPrimaryWeapon->ClipCurrentAmmo));
	}
	
	
}

void AFPSBaseCharacter::StopFirePrimary()
{
	//关闭计时器
	if (ServerPrimaryWeapon->IsAutomatic)
	{
		GetWorldTimerManager().ClearTimer(AutoMaticFireTimerHandle);

		//重置后坐力相关
		ResetRecoil();

		//更改IsFiring
		ServerStopFiring();
	}
}

void AFPSBaseCharacter::RifleLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	FVector EndLocation;
	FVector CameraForwardVector = UKismetMathLibrary::GetForwardVector(CameraRotation);
	TArray<AActor*> IgnoreActors;
	IgnoreActors.Add(this);
	FHitResult HitResult;
	if (ServerPrimaryWeapon)
	{
		if (IsMoving)
		{
			//x, y, z加入随机偏移
			FVector Vector = CameraLocation + CameraForwardVector * ServerPrimaryWeapon->BulletDistance;
			float RandomX = UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			float RandomY =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			float RandomZ =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			EndLocation = FVector(Vector.X + RandomX, Vector.Y + RandomY, Vector.Z + RandomZ);
		}
		else
		{
			EndLocation = CameraLocation + CameraForwardVector * ServerPrimaryWeapon->BulletDistance;
		}
	}
	bool HitSuccess = UKismetSystemLibrary::LineTraceSingle(GetWorld(), CameraLocation, EndLocation, ETraceTypeQuery::TraceTypeQuery1, false, IgnoreActors, 
		EDrawDebugTrace::None, HitResult, true, FLinearColor::Red, FLinearColor::Green, 3.0f);

	if (HitSuccess)
	{
		UKismetSystemLibrary::PrintString(GetWorld(), FString::Printf(TEXT("hit actor name: %s"), *HitResult.GetActor()->GetName()));
		
		AFPSBaseCharacter* HitActor = Cast<AFPSBaseCharacter>(HitResult.GetActor());
		if (HitActor)
		{
			//玩家：应用伤害
			DamagePlayer(HitResult.PhysMaterial.Get(), HitResult.GetActor(), CameraLocation, HitResult);
		}
		else
		{
			//墙：生成弹孔（多播）
			FRotator XRotator = UKismetMathLibrary::MakeRotFromX(HitResult.Normal);
			MultiSpawnBulletHole(HitResult.Location, XRotator);
		}
		
	}
}

void AFPSBaseCharacter::FireWeaponSniper()
{
	//判断弹药是否足够
	if (ServerPrimaryWeapon->ClipCurrentAmmo > 0 && !IsReloading && !IsFiring)
	{
		//（服务端）减少弹药、射线检测、伤害应用、弹孔生成
		if (UKismetMathLibrary::VSize(GetVelocity()) > 0.1f)
		{
			ServerFireSniperWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), true);
		}
		else
		{
			ServerFireSniperWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), false);
		}
		
		//（客户端）枪体动画、手臂动画、声效、屏幕抖动、后坐力、枪口闪光粒子、连击、瞄准UI
		ClientFire();
	}
	
}

void AFPSBaseCharacter::StopFireSniper()
{
}

void AFPSBaseCharacter::SniperLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	FVector EndLocation;
	FVector CameraForwardVector = UKismetMathLibrary::GetForwardVector(CameraRotation);
	TArray<AActor*> IgnoreActors;
	IgnoreActors.Add(this);
	FHitResult HitResult;
	if (ServerPrimaryWeapon)
	{
		//是否开镜
		if (IsAiming)
		{
			if (IsMoving)
			{
				//x, y, z加入随机偏移
				FVector Vector = CameraLocation + CameraForwardVector * ServerPrimaryWeapon->BulletDistance;
				float RandomX = UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
				float RandomY =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
				float RandomZ =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
				EndLocation = FVector(Vector.X + RandomX, Vector.Y + RandomY, Vector.Z + RandomZ);
			}
			else
			{
				EndLocation = CameraLocation + CameraForwardVector * ServerPrimaryWeapon->BulletDistance;
			}
			ClientEndAiming();
		}
		else
		{
			//x, y, z加入随机偏移
			FVector Vector = CameraLocation + CameraForwardVector * ServerPrimaryWeapon->BulletDistance;
			float RandomX = UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			float RandomY =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			float RandomZ =	UKismetMathLibrary::RandomFloatInRange(-ServerPrimaryWeapon->MovingFireRandomRange,ServerPrimaryWeapon->MovingFireRandomRange);
			EndLocation = FVector(Vector.X + RandomX, Vector.Y + RandomY, Vector.Z + RandomZ);
		}
	}
	bool HitSuccess = UKismetSystemLibrary::LineTraceSingle(GetWorld(), CameraLocation, EndLocation, ETraceTypeQuery::TraceTypeQuery1, false, IgnoreActors, 
		EDrawDebugTrace::None, HitResult, true, FLinearColor::Red, FLinearColor::Green, 3.0f);

	if (HitSuccess)
	{
		UKismetSystemLibrary::PrintString(GetWorld(), FString::Printf(TEXT("hit actor name: %s"), *HitResult.GetActor()->GetName()));
		
		AFPSBaseCharacter* HitActor = Cast<AFPSBaseCharacter>(HitResult.GetActor());
		if (HitActor)
		{
			//玩家：应用伤害
			DamagePlayer(HitResult.PhysMaterial.Get(), HitResult.GetActor(), CameraLocation, HitResult);
		}
		else
		{
			//墙：生成弹孔（多播）
			FRotator XRotator = UKismetMathLibrary::MakeRotFromX(HitResult.Normal);
			MultiSpawnBulletHole(HitResult.Location, XRotator);
		}
		
	}
}

void AFPSBaseCharacter::DelaySniperShootCallback()
{
	IsFiring = false;
}

void AFPSBaseCharacter::FireWeaponSecondary()
{
	//判断弹药是否足够
	if (ServerSecondaryWeapon->ClipCurrentAmmo > 0 && !IsReloading)
	{
		//（服务端）减少弹药、射线检测、伤害应用、弹孔生成
		if (UKismetMathLibrary::VSize(GetVelocity()) > 0.1f)
		{
			ServerFirePistolWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), true);
		}
		else
		{
			ServerFirePistolWeapon(PlayerCamera->GetComponentLocation(), PlayerCamera->GetComponentRotation(), false);
		}
		
		//（客户端）枪体动画、手臂动画、声效、屏幕抖动、后坐力、枪口闪光粒子、连击、瞄准UI
		ClientFire();

	}
	
}

void AFPSBaseCharacter::StopFireSecondary()
{
	ServerStopFiring();
}

void AFPSBaseCharacter::PistolLineTrace(FVector CameraLocation, FRotator CameraRotation, bool IsMoving)
{
	FVector EndLocation;
	FVector CameraForwardVector;
	TArray<AActor*> IgnoreActors;
	IgnoreActors.Add(this);
	FHitResult HitResult;
	if (ServerSecondaryWeapon)
	{
		if (IsMoving)
		{
			FRotator Rotator;
			Rotator.Roll = CameraRotation.Roll;
			Rotator.Yaw = CameraRotation.Yaw + UKismetMathLibrary::RandomFloatInRange(PistolSpreadMin, PistolSpreadMax);
			Rotator.Pitch = CameraRotation.Pitch + UKismetMathLibrary::RandomFloatInRange(PistolSpreadMin, PistolSpreadMax);
			CameraForwardVector = UKismetMathLibrary::GetForwardVector(Rotator);
			//x, y, z加入随机偏移
			FVector Vector = CameraLocation + CameraForwardVector * ServerSecondaryWeapon->BulletDistance;
			float RandomX = UKismetMathLibrary::RandomFloatInRange(-ServerSecondaryWeapon->MovingFireRandomRange,ServerSecondaryWeapon->MovingFireRandomRange);
			float RandomY =	UKismetMathLibrary::RandomFloatInRange(-ServerSecondaryWeapon->MovingFireRandomRange,ServerSecondaryWeapon->MovingFireRandomRange);
			float RandomZ =	UKismetMathLibrary::RandomFloatInRange(-ServerSecondaryWeapon->MovingFireRandomRange,ServerSecondaryWeapon->MovingFireRandomRange);
			EndLocation = FVector(Vector.X + RandomX, Vector.Y + RandomY, Vector.Z + RandomZ);
		}
		else
		{
			//旋转加随机偏移（根据射击的快慢
			FRotator Rotator;
			Rotator.Roll = CameraRotation.Roll;
			Rotator.Yaw = CameraRotation.Yaw + UKismetMathLibrary::RandomFloatInRange(PistolSpreadMin, PistolSpreadMax);
			Rotator.Pitch = CameraRotation.Pitch + UKismetMathLibrary::RandomFloatInRange(PistolSpreadMin, PistolSpreadMax);
			CameraForwardVector = UKismetMathLibrary::GetForwardVector(Rotator);
			EndLocation = CameraLocation + CameraForwardVector * ServerSecondaryWeapon->BulletDistance;
		}
	}
	bool HitSuccess = UKismetSystemLibrary::LineTraceSingle(GetWorld(), CameraLocation, EndLocation, ETraceTypeQuery::TraceTypeQuery1, false, IgnoreActors, 
		EDrawDebugTrace::None, HitResult, true, FLinearColor::Red, FLinearColor::Green, 3.0f);

	PistolSpreadMax += ServerSecondaryWeapon->SpreadWeaponMaxIndex;
	PistolSpreadMin -= ServerSecondaryWeapon->SpreadWeaponMinIndex;
	
	if (HitSuccess)
	{
		UKismetSystemLibrary::PrintString(GetWorld(), FString::Printf(TEXT("hit actor name: %s"), *HitResult.GetActor()->GetName()));
		
		AFPSBaseCharacter* HitActor = Cast<AFPSBaseCharacter>(HitResult.GetActor());
		if (HitActor)
		{
			//玩家：应用伤害
			DamagePlayer(HitResult.PhysMaterial.Get(), HitResult.GetActor(), CameraLocation, HitResult);
		}
		else
		{
			//墙：生成弹孔（多播）
			FRotator XRotator = UKismetMathLibrary::MakeRotFromX(HitResult.Normal);
			MultiSpawnBulletHole(HitResult.Location, XRotator);
		}
		
	}
}

void AFPSBaseCharacter::DelaySpreadWeaponCallback()
{
	PistolSpreadMin = 0;
	PistolSpreadMax = 0;
}

void AFPSBaseCharacter::DelayPlayArmReloadCallback()
{
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (CurrentServerWeapon)
	{
		//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("dalay")));
		int32 GunCurrentAmmo = CurrentServerWeapon->GunCurrentAmmo;
		int32 ClipCurrentAmmo = CurrentServerWeapon->ClipCurrentAmmo;
		int32 const MaxClipAmmo = CurrentServerWeapon->MaxClipAmmo;

		IsReloading = false;
		//是否装填全部枪体子弹
		if (MaxClipAmmo - ClipCurrentAmmo >= GunCurrentAmmo)
		{
			ClipCurrentAmmo += GunCurrentAmmo;
			GunCurrentAmmo = 0;
		}
		else
		{
			GunCurrentAmmo -= MaxClipAmmo - ClipCurrentAmmo;
			ClipCurrentAmmo = MaxClipAmmo;
		}
		CurrentServerWeapon->GunCurrentAmmo = GunCurrentAmmo;
		CurrentServerWeapon->ClipCurrentAmmo = ClipCurrentAmmo;
		ClientUpdateAmmoUI(ClipCurrentAmmo, GunCurrentAmmo);
	}
	
}

void AFPSBaseCharacter::DamagePlayer(UPhysicalMaterial* PhysicalMaterial, AActor* DamagedActor, FVector& HitFromDirection, FHitResult& HitInfo)
{
	//位置不同，伤害不同
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (CurrentServerWeapon)
	{
		switch (PhysicalMaterial->SurfaceType)
		{
		case SurfaceType1:
			{
				//head
				UGameplayStatics::ApplyPointDamage(DamagedActor, CurrentServerWeapon->BaseDamege * 4 , HitFromDirection, HitInfo, GetController(), this, UDamageType::StaticClass());
			}
			break;
		case SurfaceType2:
			{
				//body
				UGameplayStatics::ApplyPointDamage(DamagedActor, CurrentServerWeapon->BaseDamege * 1 , HitFromDirection, HitInfo, GetController(), this, UDamageType::StaticClass());
			}
			break;
		case SurfaceType3:
			{
				//arm
				UGameplayStatics::ApplyPointDamage(DamagedActor, CurrentServerWeapon->BaseDamege * 0.8 , HitFromDirection, HitInfo, GetController(), this, UDamageType::StaticClass());
			}
			break;
		case SurfaceType4:
			{
				//leg
				UGameplayStatics::ApplyPointDamage(DamagedActor, CurrentServerWeapon->BaseDamege * 0.7 , HitFromDirection, HitInfo, GetController(), this, UDamageType::StaticClass());
			}
			break;
		}
	}
}

void AFPSBaseCharacter::OnHit(AActor* DamagedActor, float Damage, class AController* InstigatedBy, FVector HitLocation,
	class UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection,
	const class UDamageType* DamageType, AActor* DamageCauser)
{
	Health -= Damage;
	//UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("playername: %s, health: %f"), *GetName(), Health));
	//客户端RPC，调用客户端playcontroller的方法，实现UI血量更新
	ClientUpdateHealthUI(Health);
	if (Health <= 0)
	{
		//死亡逻辑
		DeathMatchDeath(DamageCauser);
	}
}

void AFPSBaseCharacter::DeathMatchDeath(AActor* DamagePlayer)
{
	AWeaponBaseClient* CurrentClientWeapon = GetCurrentClientFPArmsWeaponActor();
	AWeaponBaseServer* CurrentServerWeapon = GetCurrentServerTPBodysWeaponActor();
	if (CurrentClientWeapon)
	{
		CurrentClientWeapon->Destroy();
	}
	if (CurrentServerWeapon)
	{
		CurrentServerWeapon->Destroy();
	}
	ClientDeathMatchDeath();
	AMultiFPSController* MultiFPSController = Cast<AMultiFPSController>(GetController());
	if (MultiFPSController)
	{
		MultiFPSController->DeathMatchDeath(DamagePlayer);
	}
}
#pragma endregion
