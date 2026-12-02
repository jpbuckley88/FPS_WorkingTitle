# Copies Epic's UE5 mannequin skeleton and the animations the soldiers use from the engine's
# template content into the project. That content is Epic's and is not kept in this repository,
# so run this once after cloning (editor closed).
param([string]$Engine = "C:\Program Files\Epic Games\UE_5.8")

$source = Join-Path $Engine "Templates\TemplateResources\High\Characters\Content\Mannequins"
$target = Join-Path $PSScriptRoot "..\..\Content\Characters\Mannequins"
if (-not (Test-Path $source)) { throw "No mannequin content at $source" }

$files = @(
    "Meshes/SK_Mannequin.uasset"
    "Anims/Death/MM_Death_Back_01.uasset"
    "Anims/Death/MM_Death_Front_01.uasset"
    "Anims/Death/MM_Death_Front_02.uasset"
    "Anims/Death/MM_Death_Front_03.uasset"
    "Anims/Death/MM_Death_Left_01.uasset"
    "Anims/Death/MM_Death_Right_01.uasset"
    "Anims/Rifle/AIM/AO_Rifle.uasset"
    "Anims/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CC.uasset"
    "Anims/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CD.uasset"
    "Anims/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CU.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Back_Med_01.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Hvy_01.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_02.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_03.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_04.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Med_01.uasset"
    "Anims/Rifle/HitReact/MM_HitReact_Front_Med_02.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Bwd.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Bwd_Left.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Bwd_Right.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Fwd.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Fwd_Left.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Fwd_Right.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Left.uasset"
    "Anims/Rifle/Jog/MF_Rifle_Jog_Right.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_Apex.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_Fall_Land.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_Fall_Loop.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_RecoveryAdditive.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_Start.uasset"
    "Anims/Rifle/Jump/MM_Rifle_Jump_Start_Loop.uasset"
    "Anims/Rifle/MF_Rifle_Idle_ADS.uasset"
    "Anims/Rifle/MM_Rifle_DryFire.uasset"
    "Anims/Rifle/MM_Rifle_Equip.uasset"
    "Anims/Rifle/MM_Rifle_Fire.uasset"
    "Anims/Rifle/MM_Rifle_Reload.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Bwd.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Bwd_Left.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Bwd_Right.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Fwd.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Fwd_Left.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Fwd_Right.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Left.uasset"
    "Anims/Rifle/Walk/MF_Rifle_Walk_Right.uasset"
)
foreach ($file in $files) {
    $to = Join-Path $target $file
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    Copy-Item (Join-Path $source $file) $to -Force
}
Write-Host "Copied $($files.Count) files to $target"
