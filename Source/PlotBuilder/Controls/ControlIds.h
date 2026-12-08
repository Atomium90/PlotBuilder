#pragma once

#include "CoreMinimal.h"

/**
 *  The ids of the remappable lines that code refers to: the mapping names set on the keys in the input mapping contexts. A screen that
 *  closes on the key that opened it asks for its line by one of these, so it follows the key the player chose.
 */
namespace ControlIds
{
	inline const FName& Interact()
	{
		static const FName Id(TEXT("Interact"));
		return Id;
	}

	inline const FName& Shop()
	{
		static const FName Id(TEXT("Menu_Shop"));
		return Id;
	}

	inline const FName& Bag()
	{
		static const FName Id(TEXT("Menu_Bag"));
		return Id;
	}

	inline const FName& ToolUse()
	{
		static const FName Id(TEXT("Tool_Use"));
		return Id;
	}

	inline const FName& ToolSecond()
	{
		static const FName Id(TEXT("Tool_Second"));
		return Id;
	}

	inline const FName& Notebook()
	{
		static const FName Id(TEXT("Menu_Notebook"));
		return Id;
	}
}
