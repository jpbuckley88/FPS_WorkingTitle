#include "FPSGameplayTags.h"

namespace FPSTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_Bunker, "Infrastructure.Bunker", "Forward spawn point; squad-tier support.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_MortarBattery, "Infrastructure.MortarBattery", "Powers squad-leader fire support.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_SensorArray, "Infrastructure.SensorArray", "Powers platoon-leader recon.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_MotorPool, "Infrastructure.MotorPool", "Powers platoon-leader vehicle call-ins.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_AntiAirBattery, "Infrastructure.AntiAirBattery", "Denies enemy air support while operational.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_CommandUplink, "Infrastructure.CommandUplink", "Powers the company commander's reinforcement wave.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_SupplyDepot, "Infrastructure.SupplyDepot", "Powers squad-leader supply drops.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_Airfield, "Infrastructure.Airfield", "Powers platoon-leader air strikes.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_ArtilleryEmplacement, "Infrastructure.ArtilleryEmplacement", "Powers the company commander's artillery barrage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Infrastructure_SignalJammer, "Infrastructure.SignalJammer", "Powers the company commander's jamming.");
}
