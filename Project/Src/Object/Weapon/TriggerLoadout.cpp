#include "TriggerLoadout.h"

#include <algorithm>

TriggerLoadout::TriggerLoadout(void) :
	main{ TriggerType::KOGETSU, TriggerType::ASTEROID, TriggerType::GRASS_HOPPER, TriggerType::SHIELD },
	sub{ TriggerType::HOUND, TriggerType::SENKU, TriggerType::NONE, TriggerType::NONE }
{
}

std::vector<TriggerType> TriggerLoadout::GetList(SIDE side) const
{
	std::vector<TriggerType> list;
	for (const TriggerType type : Slots(side))
	{
		if (type != TriggerType::NONE) { list.push_back(type); }
	}
	return list;
}

bool TriggerLoadout::Has(SIDE side, TriggerType type) const
{
	const SlotArray& slots = Slots(side);
	return std::find(slots.begin(), slots.end(), type) != slots.end();
}

bool TriggerLoadout::CanEquip(SIDE side, TriggerType type)
{
	if (type == TriggerType::KOGETSU) { return side == SIDE::Main; }
	if (type == TriggerType::SENKU) { return side == SIDE::Sub; }
	return true;
}

TriggerLoadout& TriggerLoadout::Selected(void)
{
	static TriggerLoadout loadout;
	return loadout;
}