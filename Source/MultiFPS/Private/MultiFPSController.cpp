// Fill out your copyright notice in the Description page of Project Settings.


#include "MultiFPSController.h"


void AMultiFPSController::PlayerCameraShake(TSubclassOf<UCameraShakeBase> CameraShake)
{
	ClientStartCameraShake(CameraShake, 1, ECameraShakePlaySpace::CameraLocal, FRotator::ZeroRotator);
}
