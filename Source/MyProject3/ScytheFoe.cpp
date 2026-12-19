#include "ScytheFoe.h"
#include "Components/CapsuleComponent.h"

float AScytheFoe::GetBodyRadius() const
{
	return GetCapsuleComponent()->GetScaledCapsuleRadius();
}
