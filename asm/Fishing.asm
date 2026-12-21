
.open "work/DIGIMON/FISH_REL.BIN",0x80070000
.psx

.org 0x80079ab8
  jal getBestFishingRod

.org 0x80077ec0
  jal hasFoodItem
  
.org 0x80079c48
  jal isFishing

.definelabel FISH_drawSprite3D, 0x80071f44
.definelabel FISH_drawRodSegments, 0x8007756c

; FISH_bobberCommand only. Leave fish, splashes and HUD sprites alone.
.org 0x80073fc8
  jal drawFishingFloat

.org 0x800795e0
  jal drawFishingRod

; Use only the last sector already read for FISH_REL, after FishingData.
.org 0x8007d96c
.area 0x8007e000-.
  .importobj "compiled/IceFishing.lib"
  .notice "Fishing last sector space left: " + (0x8007e000-.) + " bytes"
.endarea

.close