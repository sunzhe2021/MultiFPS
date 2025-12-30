// Fill out your copyright notice in the Description page of Project Settings.


#include "KismetMultiFPSLibrary.h"


void UKismetMultiFPSLibrary::SortScores(TArray<FDeathMatchPlayerData>& Scores)
{
	//Scores.Sort([](const FDeathMatchPlayerData& a, const FDeathMatchPlayerData& b){return a.PlayerScore > b.PlayerScore;});
	QuickSortScores(Scores, 0, Scores.Num() - 1);
}

TArray<FDeathMatchPlayerData>& UKismetMultiFPSLibrary::QuickSortScores(TArray<FDeathMatchPlayerData>& Scores, int start,
	int end)
{
	if (start >= end)
	{
		return Scores;
	}
	int i = start, j = end;
	FDeathMatchPlayerData temp = Scores[i];
	while (i != j)
	{
		while (j > i && Scores[j].PlayerScore <= temp.PlayerScore)
		{
			j --;
		}
		Scores[i] = Scores[j];
		while (j > i && Scores[i].PlayerScore >= temp.PlayerScore)
		{
			i ++;
		}
		Scores[j] = Scores[i];
	}
	Scores[i] = temp;

	QuickSortScores(Scores, start, i - 1);
	QuickSortScores(Scores, i + 1, end);

	return Scores;
}
