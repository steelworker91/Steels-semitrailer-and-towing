# Steel's Semitrailer and Towing (framework)

Semitrailers, dollies and tow hitches for Arma Reforger trucks. The framework contains **all the scripts**, the fifth wheel and tow hitch models and one flatbed semitrailer with an M923A1 tractor.
**SSTTExpanded** has no scripts of its own, only models, textures, prefabs and configs: more trailers (carrier, supply, fuel, lowbed, dolly), the Soviet, FIA, MERDC and tan sets and tow hitches for the vanilla trucks.

So a mod that only depends on the framework can use everything the trailers can do: vehicle decks, supply boxes, fuel tanks, straps. Nothing of SSTTExpanded is needed for that.

This readme is for modders who want their trucks to pull the trailers, or who make their own trailers:

- [A. Adding the framework to an existing truck mod](#a-adding-the-framework-to-an-existing-truck-mod)
  (someone else's mod, or one of yours that is already published and should stay as it is)
- [B. Building it into your own truck mod](#b-building-it-into-your-own-truck-mod)
- [C. Your own trailers](#c-your-own-trailers)

Both use the same two pieces on the truck: the `SST_SemiTractorComponent` and the fifth wheel model.

---

## How it works, in short

- There is no physics joint between truck and trailer. The tractor keeps the trailer's **kingpin** on its **fifth wheel** and moves the trailer behind it every frame (on every machine, nothing about the pose is sent over the network).
- While coupled, the trailer hangs in the tractor's **hierarchy** on the clients (`AddChild`) and is set relative to it. With ping the engine corrects the driver's truck after the scripts have run; only what hangs below the truck moves along with that, the way vanilla keeps seats and turrets on a vehicle. The server keeps the trailer out of the truck's hierarchy. On uncoupling the trailer leaves the hierarchy again.
- On the driver's machine a coupled trailer does **not collide with vehicles**. When the server corrects the driver's prediction, the engine puts the truck back where the server had it (speed × ping behind, about 9 m at 200 km/h with 160 ms) and replays the last inputs. The trailer stays where it is, so the truck drove into the colliders around the trailer's axles and was thrown up, and the whole train jumped back and forth at speed. The server and the other players keep the trailer's collision with vehicles; on uncoupling it collides on the driver's machine again.
- The colliders over the tractor (`m_sNoVehicleGeoms`, on the tanker the whole tank) never collide with vehicles, so a truck can back under the trailer. A **destroyed** trailer can't be coupled any more: once no vehicle stands under it, those colliders collide with vehicles again, until it is repaired.
- The **origin of every trailer is its kingpin**. The tractor only needs to know where the kingpin sits on its fifth wheel: that is `m_vFifthWheel`, in the truck's own space.
- Coupling: back the truck under a parked trailer, the jaws lock once the kingpin is on the plate.
  Uncoupling is a user action at the front left of the trailer.
- The fifth wheel model is only the visual part. Coupling, pulling and uncoupling are done by the script with `m_vFifthWheel`, the model needs no colliders of its own.

## What you need

|                                     |                                                                                  |
| ----------------------------------- | -------------------------------------------------------------------------------- |
| Framework addon GUID                | `6ACF29CF396C1940`                                                               |
| Arma Reforger GUID                  | `58D0FB3206B6F859`                                                               |
| Tractor component                   | `SST_SemiTractorComponent`                                                       |
| Fifth wheel prefab                  | `{147669274E520343}Prefabs/Vehicles/Wheeled/Semitrailer/Parts/SST_FifthWheel.et` |
| Tow hitch prefab (rear of trailers) | `{B77BB5BB2F64142D}Prefabs/Vehicles/Wheeled/Semitrailer/Parts/SST_TowHitch.et`   |
| Example tractor                     | `{351C630225F76D93}Prefabs/Vehicles/Wheeled/Semitrailer/SST_M923A1_Tractor.et`   |
| Example trailer                     | `{C174CBB6F089C2EB}Prefabs/Vehicles/Wheeled/Semitrailer/SST_Semitrailer_Base.et` |

### `SST_SemiTractorComponent` settings

| Attribute                    | Default       | What it does                                                                                                                                                                              |
| ---------------------------- | ------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `m_vFifthWheel`              | `0 1.37 -2.3` | Kingpin position on the fifth wheel, truck space (x right, y up, z forward). See [Finding m_vFifthWheel](#finding-m_vfifthwheel).                                                         |
| `m_sTrailerPrefab`           | empty         | Trailer that spawns already coupled together with the truck. Empty = the truck spawns alone.                                                                                              |
| `m_fCoupleRadius`            | `0.45`        | How close the kingpin has to be to the plate before the jaws lock [m].                                                                                                                    |
| `m_fCoupleSpeed`             | `1.5`         | Max truck speed for coupling and uncoupling [m/s].                                                                                                                                        |
| `m_fMaxArticulation`         | `70`          | Max angle between truck and trailer [deg].                                                                                                                                                |
| `m_fMaxPitch` / `m_fMaxRoll` | `15` / `6`    |  How far the bogie of a trailer may hang down below the fifth wheel while its wheels are in the air, and max roll of the trailer against the truck [deg]. Wheels on the ground always follow the ground. |
| `m_fHandCoupleRadius`        | `0`           | Distance for coupling a drawbar trailer (dolly) by hand, 0 = what the action allows [m].                                                                                                  |
| `m_bTowHitch`                | off           | The truck has a tow hitch instead of a fifth wheel: only drawbar trailers (dollies) couple.                                                                                               |
| `m_sHitchContext`            | empty         | Action context that marks the tow hook (vanilla trucks: `tow_hook`). With a fifth wheel as well, the truck takes a dolly on the hook and a semitrailer on the fifth wheel, one at a time. |
| `m_bKingpinMass`             | off           | Adds the weight on the kingpin to the physics mass of the truck. Off by default, see below. |
| `m_fMaxKingpinLoad`          | `0.8`         | With `m_bKingpinMass` on: most a semitrailer adds to the mass of the truck, times the truck's own physics mass (M923A1: 8071 kg, Ural 4320: 7062 kg). |
| `m_fTrainDrag`               | `1`           | How much the mass of the whole train slows the truck down. `1` = the engine pulls away like in a vehicle of that mass, `0` = the train costs nothing (with `m_bKingpinMass` on: only the weight on the fifth wheel counts). |
| `m_fTrainPush`               | `0`           | Braking with a train: how much of the mass that is not on the truck pushes it while the driver brakes. `0` = the trailers brake themselves completely, `1` = they have no brakes. With `0` the train does not lengthen the braking distance, with `m_bKingpinMass` on the weight on the fifth wheel does: an M923A1 with a loaded semitrailer then brakes with about 3.3 to 3.7 m/s2, where a loaded tractor of its time had to reach about 3.3 m/s2 (FMVSS 121 before 2009: 355 ft from 60 mph). The brakes of a vehicle can't be changed from script, so that mass goes into the wheels of the truck (`WheelSetMassState`): heavy wheels take longer to stop, without any weight on the suspension. It counts for the handbrake too. |
| `m_bObstacles`               | on            | The trailer stops at buildings, walls and rocks: it slides off where a small turn about the kingpin frees it, otherwise the truck is held there. Trees, fences and other things a truck knocks over don't stop it. Only the server checks; while the trailer touches something the clients get its angle and follow it. |

The truck keeps its own physics mass while it tows. The mass of the train works through the engine: its peak torque and power go down by the ratio of the mass the truck moves by its own physics to the mass of the whole train, the way vanilla does it for a damaged engine. The brakes are not changed, how much the train lengthens the braking distance is set with `m_fTrainPush`.

Why the truck is not made heavier: vanilla sets its vehicles to their curb weight and tunes them for it (BI wiki, *Vehicle: Wheeled Simulation*), no vanilla script changes the mass of a vehicle. The rear axles of the M923A1 have 10 cm of travel (`SpringRate 185`, `MaxTravelUp 0.1`); with the weight on the kingpin on top (3150 kg with the base trailer, up to 6457 kg with `m_fMaxKingpinLoad 0.8`) they work deep in that travel and swing longer. Vehicles are server authoritative: the driver's machine predicts its truck and replays its inputs whenever the server corrects it, so the longer the ping, the more a small difference grows. A coupled truck hopped on its rear axles at about 130 ms ping. On an open road SST changes two things on the truck itself, its engine pull (as vanilla does for engine damage) and its mass (which vanilla never does).

`m_bKingpinMass` adds the weight on the kingpin anyway (trailer mass incl. load × (1 − `m_fAxleShare`) × `m_fKingpinLoad`, default 1, at most `m_fMaxKingpinLoad` × the truck's own mass): the truck sits deeper, leans more and takes longer to stop. Uncoupled it has its own mass again. `m_fKingpinLoad 0` on a trailer leaves its weight out. Drawbar trailers (dollies) add nothing. How much the trailer's own suspension and roll are damped is `m_fDamping` on `SST_SemiTrailerComponent` (default `0.7`, 1 = no bouncing at all).

### Engine of a tractor

`SST_M923A1_Tractor` has twice the engine of the vanilla M923A1 (360 kW, 1858 Nm, clutch 3060 Nm), so it can pull a loaded train. Its reverse gear is 5.38 instead of 10.76 and the reverse throttle curve sits at half the engine speed:

```
BaseVehicleNodeComponent "{20FB66C5B2237133}" {
 components {
  SCR_CarControllerComponent "{20FB66C5BC92275B}" {
   ReverseCurve {
    1000 0.8 1200 0.5 1400 0
   }
  }
 }
}
VehicleWheeledSimulation "{731B26FCA2F19855}" {
 Simulation Wheeled "{4D8B26DEA5F25978}" {
  Engine Engine Engine {
   MaxPower 360
   MaxTorque 1858
  }
  Clutch Clutch Clutch {
   MaxClutchTorque 3060
  }
  Gearbox Gearbox Gearbox {
   Reverse 5.38
  }
 }
}
```

With twice the torque through the vanilla reverse gear the truck stuttered on a dedicated server whenever it backed up. Half the ratio and the vanilla throttle limits at half the engine speed give the wheels the torque and the top speed of the vanilla truck in reverse. If you give your own tractor more power, check its reverse gear the same way: the Ural-4320 did not need it, its reverse gear (5.2) is about as long as its first (5.07).

The US tractor (and every variant of it) has a manual gearbox: `TransmissionRND 0` in its `SCR_CarControllerComponent`. Vanilla sets `TransmissionRND 1` on the vehicles with an automatic transmission (M923A1 with the Allison MT654CR, HMMWV, LAV-25) and leaves it off on the ones with a manual one (Ural-4320 with the Kamaz 141, UAZ, M151); `HasAutomaticGearbox()` then is false, and a player who has set the driving assistance in the game settings to "None" shifts by hand. With "Partial" or "Full" the game shifts for him, as on the Ural. The gears stay the five of the MT654CR (4.17, 2.21, 1.66, 1.27, 1); vanilla has no truck gearbox with six.

SSTTExpanded also has 900 hp tractors, `SST_M923A1_Tractor_900` (US) and `Soviet/SST_Ural4320_Tractor_900`: 900 PS = 662 kW, torque and clutch scaled from the vanilla engine by the same factor (M923A1: 3417 Nm, clutch 5627; Ural-4320: 3321 Nm, clutch 3761). The M923A1 gets its reverse gear by the rule above: 10.76 / 3.68 = 2.93 and `ReverseCurve 544 0.8 653 0.5 761 0`; the Ural-4320 keeps its own. On both sides in front of the doors they carry a small black "900" (18 x 8 cm), a vehicle part like the vanilla `Ural4320_FIA_CoatOfArms_decal.et` (`Parts/SST_Decal900_M923.et`, `Parts/SST_Decal900_Ural.et`, material `SST_Decal900.emat`: black rough paint in `SST_Decal900_BCR.edds`, reflections as the vanilla `Coat_of_arms_FIA.emat`). M923A1: on the cowl panel between the fender and the vanilla placard (the placard is a decal of the vanilla body, a quad on top of it is hidden). Ural-4320: on the panel under the air intake, in front of the door hinges. The quads sit 5 mm in front of the panel of the vanilla body (LOD0, plane fitted per side), made in `_sst_work/badge/SST_900Badge.blend`. Like the normal tractors the green and the Soviet one are in the Game Master and at the heavy vehicle depot (`VehicleService_*_Medium`): catalog entry with `m_eValidEditorModes 33` and a `VEHICLE_MEDIUM` slot, the price is the one of the tractor they inherit from.

The tractors with the fifth wheel (`SST_M923A1_Tractor` and the Soviet `SST_Ural4320_Tractor`, so all their variants) honk with the horn of the 9500 hp Ural: `Sounds/Vehicles/SST_Ural9500/SST_Ural9500_Horn.acp`, a copy of the vanilla `Vehicles_M923A1_Horn.acp` (same `HornState` signal) with its own sample, in the framework. Vanilla gives the M923A1 and the Ural that M923A1 horn in their `SCR_VehicleSoundComponent` (`Filenames +`). An entry can't be taken out of an inherited list, so the tractors set the whole list: the files of `Wheeled_Base.et` and of the vanilla truck, with the 9500 hp horn instead of the vanilla one. If vanilla adds sound files to those prefabs, add them here too.

---

## A. Adding the framework to an existing truck mod

Use this when the truck mod is not yours, or when it is yours but want to have the framework seperate from the main mod. You make a small extra addon (a "compatability" addon) that sits on top of both mods.

### 1. Create the compatibility addon

1. Workbench launcher → **Create new project**, e.g. `MyTrucks_SST`.
2. Add the dependencies to the project (in the launcher's project settings, or directly in its
   `addon.gproj`):
   - Steel's Semitrailer and Towing (`6ACF29CF396C1940`)
   - the truck mod
   - Arma Reforger (`58D0FB3206B6F859`, normally already there)
3. Load both mods together with your addon, so their prefabs show up in the Resource Browser.

`addon.gproj` then looks like this:

```
GameProject {
 ID "MyTrucks_SST"
 GUID "<your GUID>"
 TITLE "My Trucks - Semitrailers"
 Dependencies {
  "6ACF29CF396C1940" "<GUID of the truck mod>" "58D0FB3206B6F859"
 }
}
```

### 2. Pick how the truck gets the fifth wheel

**Option 1 – a tractor version of the truck (recommended).**
Right click the truck prefab in the Resource Browser → **Inherit**, save it in your addon, e.g.
`Prefabs/Vehicles/Wheeled/MyTruck/MyTruck_Tractor.et`. The original truck stays untouched and the tractor is a separate vehicle in the Game Master. This is how the framework does it with the M923A1 (`SST_M923A1_Tractor.et` inherits the vanilla `M923A1.et`).

**Option 2 – every truck of that type gets it.**
Right click the truck prefab → **Override in "MyTrucks_SST"**. Every one of these trucks in every world then has the fifth wheel. Use this only when the truck really should always be a tractor.
SSTTExpanded uses overrides for the vanilla `M923A1.et` and `Ural4320.et`, but only to give them a tow hitch for dollies (see [Tow hook for dollies](#tow-hook-for-dollies)).

### 3. Add the tractor component

Open your prefab, select the root entity → **Add component** → `SST_SemiTractorComponent`.
Set at least `m_vFifthWheel` (next step). For a plain semitrailer tractor that is all.

### 4. Put the fifth wheel model on the truck

The fifth wheel is a child prefab in a slot of the truck's `SlotManagerComponent`:

1. Find the `SlotManagerComponent` on the truck. Vanilla based trucks already have one; if the truck has none, add it.
2. **Slots → +** → `EntitySlotInfo`, name it `FifthWheel`.
3. `Prefab` = `SST_FifthWheel.et`, then move it with `Offset` until the plate sits on the frame behind the cab.
4. Set `m_vFifthWheel` from that offset (below).

Result, as it is in `SST_M923A1_Tractor.et`:

```
SST_SemiTractorComponent "{...}" {
 m_vFifthWheel 0 1.37 -2.3
}
SlotManagerComponent "{55BCE45E438E4CFF}" {
 Slots {
  EntitySlotInfo FifthWheel {
   Offset 0 0 -0.6
   Prefab "{147669274E520343}Prefabs/Vehicles/Wheeled/Semitrailer/Parts/SST_FifthWheel.et"
  }
 }
}
```

> In a child prefab or an override, keep the **component GUID of the parent** (`{55BCE45E438E4CFF}` above is the vanilla one). Workbench does that for you when you edit the inherited component. A second `SlotManagerComponent` with a new GUID does not work.

### Finding m_vFifthWheel

The stock fifth wheel model has its kingpin point **1.37 m above and 1.7 m behind its own origin**.
So with the slot offset `Offset = (x, y, z)`:

```
m_vFifthWheel = (x, y + 1.37, z - 1.7)
```

Examples from the mods:

| Truck                           | Slot `Offset`   | `m_vFifthWheel` |
| ------------------------------- | --------------- | --------------- |
| M923A1                          | `0 0 -0.6`      | `0 1.37 -2.3`   |
| Ural-4320                       | `0 -0.05 -0.47` | `0 1.32 -2.17`  |
| Dolly (child entity, same rule) | `0 -0.95 -1.5`  | `0 0.42 -3.2`   |

If the truck's frame is higher or lower than on these trucks, change only `y` of the offset and add 1.37 again. The plate should sit about where a real one would: over or slightly ahead of the rear axle(s).

### 5. Optional extras

- **Paint the fifth wheel**: on the slot's prefab, or with a child prefab of `SST_FifthWheel.et`, use a `MaterialAssignClass` on its `MeshObject` with `SourceMaterial "SST_FifthWheelPaint"` and your own material. Example: `SST_FifthWheel_CIVBlue.et` in SSTTExpanded.
- **Spawn with a trailer**: set `m_sTrailerPrefab` to a trailer prefab.
- **Camera**: long trains are easier to drive with the camera further back. The framework tractors use `SCR_VehicleCameraDataComponent` with `m_fHeight 4`, `m_fDist_Min 13`, `m_fDist_Max 21`, `m_fDist_Desired 16`.
- **Game Master filter**: add `TRAIT_STEELS_TRUCKS` to `m_aAuthoredLabels` of the truck's `SCR_EditableVehicleComponent` → `m_UIInfo`, then it shows up under the "Steel's Trucks" trait in Game Master.

### 6. Show the tractor in the Game Master

Child prefabs (option 1) are new vehicles and have to be added to a faction's entity catalog. Make an override of the catalog in your addon and append your prefab, as the framework does in
`Configs/EntityCatalog/US/Vehicles_EntityCatalog_US.conf`:

```
SCR_EntityCatalogMultiList {
 m_aMultiLists + {
  SCR_EntityCatalogMultiListEntry "{60569780DE4EE17A}" {
   m_aEntities {
    SCR_EntityCatalogEntry "{<new GUID>}" {
     m_sEntityPrefab "{<GUID>}Prefabs/Vehicles/Wheeled/MyTruck/MyTruck_Tractor.et"
     m_aEntityDataList {
      SCR_EntityCatalogEditorData "{<new GUID>}" {
      }
     }
    }
   }
  }
 }
}
```

Use the catalog of the faction the truck belongs to (`US`, `USSR`, `FIA`, `CIV`), and the `SCR_EntityCatalogMultiListEntry` GUID of the vehicle list in that catalog. If the truck mod has its own catalog, override that one the same way. Overrides (option 2) need no catalog entry, the truck is already listed.

### Vehicle depot in Conflict

To get a tractor or a trailer at the heavy vehicle depot (building mode of Conflict), three things have to be right:

- **Catalog**: its entry in the vehicle catalog of the faction is valid in building mode. `33` is Game Master and building, `BUILDING` is building only (for prefabs the Game Master already gets from somewhere else, like the trailers from `Systems.conf`):

  ```
  SCR_EntityCatalogEditorData "{...}" {
   m_eValidEditorModes 33
  }
  ```

- **Labels**: the prefab has the label of the faction (`FACTION_US`, `FACTION_USSR`) and one of the labels the depot offers: `VEHICLE_TRUCK` (tab of the trucks) or `TRAIT_STEELS_TRUCKS` (tab "Steel's Trucks", see below). It must not have `THEME_MILITARY`: construction trucks and the HQ offer everything with that label. The trailers of the framework and of SSTTExpanded are set up like that. If the Workbench plugin for the automatic labels puts `THEME_MILITARY` back on a trailer, take it out again.
- **Price**: the `CAMPAIGN` value in `m_EntityBudgetCost` of the editable component is the price in supplies. Vehicles inherit the entry from `Vehicle_Base.et` and only set the value:

  ```
  m_EntityBudgetCost {
   SCR_EntityBudgetValue "{5EDC86E4AF8908B6}" {
    m_Value 200
   }
  }
  ```

SSTTExpanded puts the MERDC tractor and trailers into the US depot and the Soviet ones into the USSR depot, in a tab of their own with the icon of the "Steel's Trucks" trait (the tractors are in the tab of the trucks as well). For that it overrides three vanilla prefabs: `Prefabs/Editor/Modes/EditorModeBuilding.et` gets the tab (a `SCR_EditorContentBrowserSaveStateDataUI` with the label `TRAIT_STEELS_TRUCKS`), and the providers of the heavy depots, `VehicleService_US_Medium.et` and `VehicleService_USSR_Medium.et`, get that label in `m_aAvailableTraits`: a tab only shows where the provider has its label. Prices: tractor 200 (as the vanilla transport truck), fuel trailer 160 (as the vanilla tanker), supply trailer 200, carrier and lowbed trailer 150, flatbed trailer 100, dolly 50.

**Tan**: SSTTExpanded also has the US set in tan 686A (FS 33446, the CARC desert tan), in `Prefabs/Vehicles/Wheeled/Semitrailer/Tan`: the tractor, the 900 hp tractor, flatbed, carrier, supply, fuel and lowbed trailer and the dolly. The tan set is for the Game Master only, not for the depot: the tractors have catalog entries without building mode and depot slot, the trailers come from `Systems.conf` and have no catalog entry (so no decommission either, they can't be bought). They swap the paint like the MERDC set: `M923A1_Base` of the truck and the paint materials of the trailers get the materials in `Assets/Vehicles/Semitrailer/Tan`, which inherit the green paint and only change its olive layers; the tractors also get `Parts/SST_FifthWheel_Tan.et`. Unlike vanilla MERDC the whole outside of the truck is tan: `M923A1_Base_Details` (grille, bumper, frame, axles, mirrors) as well, and the tan tractors put tan parts into the slots of the wheels, the spare tyre holder (with its spare wheel) and the exhaust (`Tan/Parts`); only the interior stays green. The colour is derived from vanilla: against the FS 595 colours of MERDC (forest green 34079, field drab 30118, sand 33303) the values of `M923A1_Base_MERDC.emat` are the sRGB value times 0.147 / 0.152 / 0.155 (R/G/B, within 0.004). The same factors on tan 686A (#b49d80) give `Color_1 0.103 0.094 0.078`; `Color_2` (worn paint) is darker by the same luminance ratio as in the green paint: `0.066 0.06 0.05`. The same rule for every paint layer of every material: a layer whose colour is greener than red and blue is olive paint and gets the tan at the luminance ratio it had to the green body colour (layer 4, the scratches: `0.084 0.077 0.064`; details `0.063 0.058 0.048` / `0.087 0.079 0.066`; wheel rims `0.058 0.053 0.044`); rust, bare steel and rubber stay. The trailers have tan wheels as well (rim, inner rim and hub, `SST_WheelHubPaint_Tan`): flatbed, carrier, supply and fuel trailer put `Tan/Parts/SST_TrailerWheel_Tan.et` into the wheel slots of `SST_Semitrailer_Base`; lowbed and dolly carry their wheels as children of the prefab, so the tan versions override those children by their ID (the wheel mesh, and the hub as grandchild), the way vanilla does it in `DoorSet_Barracks_01_EXT_beige.et`. The tan dolly overrides its fifth wheel child the same way with `SST_FifthWheelPaint_Tan`. Made with `_sst_work/gen_tan.py`, `_sst_work/gen_tan2.py` and `_sst_work/gen_tan3.py`.

**Decommission**: trailers and dollies have the vanilla decommission action (`SCR_ResourceEntityRefundAction`, on vehicles at `hood_front` from `Vehicle_Base.et`) as `SST_TrailerRefundAction` at the `coupling` context, added to the root prefabs `SST_Semitrailer_Base.et` (framework), `SST_Semitrailer_Lowboy.et`, `SST_Dolly.et` and their Soviet counterparts (SSTTExpanded); everything else inherits it. Like vanilla it only shows near a vehicle depot of the faction and refunds the `CAMPAIGN` price, so only trailers with an entry in the vehicle catalog of their faction can be decommissioned (MERDC and Soviet ones; the woodland US and the FIA trailers come from the Game Master only). Vanilla deletes the entity with everything that hangs on it, so it is refused while the trailer is coupled, tows something (a dolly with a semitrailer, a trailer with a dolly on its hitch) or has a load on it (`GetStrapLoads`, vehicles on the deck). Your own trailer gets it with the same entry in its `ActionsManagerComponent`, if it has a `coupling` context.

### 7. Publish

Publish the compatability addon with its dependencies set, so the Workshop pulls in the framework and the truck mod. The truck mod itself does not change.

---

## B. Building it into your own truck mod

When the truck mod is yours and may depend on the framework, put everything straight into your truck prefabs:

1. Add the framework (`6ACF29CF396C1940`) to the dependencies of your truck mod.
2. In the tractor prefab, add `SST_SemiTractorComponent` and the `FifthWheel` slot exactly as in
   [A. steps 3 to 5](#3-add-the-tractor-component).
3. Add the tractor to your faction catalog like your other trucks ([A. step 6](#6-show-the-tractor-in-the-game-master)).

Players then need the framework for your mod. If you want your trucks also work without it, keep your truck mod as it is and ship the tractors as a separate addon (part A) instead.

### Using your own fifth wheel model

You can use your own model instead of `SST_FifthWheel.et`:

- Make a prefab with a `MeshObject` for your model and a `Hierarchy` component (needed to sit in the slot), like `SST_FifthWheel.et`.
- No colliders are needed, the model is only visual.
- Measure where the kingpin goes on your plate (centre of the slot in the jaws, on top of the plate) and set `m_vFifthWheel` to that point in **truck space**. The 1.37 / 1.7 rule above is only valid for the stock model.
- Build LODs for the model as for any other vehicle part.

### Modelling the truck itself

Nothing special is needed. Leave room on the frame behind the cab for the plate and keep the rear of the truck below the trailer's deck: the trailer's frame and cargo colliders do not collide with vehicles, but they still collide with the world.

---

## Tow hook for dollies

A truck can also pull a dolly (and a semitrailer on the dolly) from its tow hook:

- **Only a tow hook, no fifth wheel**: `m_bTowHitch 1`, `m_sHitchContext "tow_hook"`,
  `m_fHandCoupleRadius 3`. The hitch point is read from the truck's `tow_hook` action context, which vanilla trucks have. This is what SSTTExpanded adds to the vanilla M923A1 and Ural-4320:

  ```
  Vehicle {
   ID "<ID of the vanilla prefab>"
   components {
    SST_SemiTractorComponent "{2806236C42B569F0}" {
     m_bTowHitch 1
     m_fHandCoupleRadius 3
     m_sHitchContext "tow_hook"
    }
   }
  }
  ```

- **Fifth wheel and tow hook**: leave `m_bTowHitch` off and set `m_sHitchContext`. A semitrailer goes on the fifth wheel, a dolly on the hook, one at a time.

If your truck has no `tow_hook` context, add a `UserActionContext` with that name to its `ActionsManagerComponent` at the hook. Dollies and the trailers with a rear tow hitch are in SSTTExpanded.

A road train moves up to 64 links behind the truck, every dolly and every trailer is one link. Coupling is not refused beyond that, the links after the 64th just stay where they stand. Each link costs a little: the engine pulls weaker with the mass of the train, and the server checks every trailer for obstacles.

---

## C. Your own trailers

A trailer is a `GenericEntity` with `SST_SemiTrailerComponent`; its origin is the kingpin. `SST_Semitrailer_Base.et` is the example. It needs a `Hierarchy` component (the base has one), a coupled trailer hangs below its tractor.

For scripts: on a coupled trailer `GetRootParent()` returns the vehicle at the front of the train on the clients, the trailer itself on the server. To find the trailer a part belongs to, use `SST_SemiTractorComponent.FindTrailerOf(entity)` (the entity or its nearest parent with a `SST_SemiTrailerComponent`).

The framework scripts give it more abilities through components on the trailer prefab:

| Ability | What goes on the trailer | Example |
| ------- | ------------------------ | ----------------------- |
| Vehicle deck (load vehicles and helicopters, unload at the rear) | `SST_VehicleCarrierComponent`, a `UserActionContext` `carrier_ramp` at the rear with `SST_UnloadCarrierAction` on it | `SST_Semitrailer_Carrier.et`, `SST_Semitrailer_Lowboy.et` |
| Straps or lashing chains for the load | `SST_CargoStrapComponent`, contexts `straps_fl/fr/rl/rr` with `SST_CargoStrapAction` (`m_iMode` 0 normal, 1 no visual straps, 2 can't come loose, 3 lashing chains) | `SST_Semitrailer_Base.et` (framework) |
| Supplies | `SCR_ResourceComponent` like on the vanilla supply truck, `SST_SupplyCargoStorageComponent` for the item room (shrinks the more supplies are loaded) | `SST_Semitrailer_Supply.et` |
| Destructible, burnt wreck | `SST_TrailerDamageManagerComponent` with a hull hit zone and `m_aWreckMaterials` (see Destruction) | `SST_Semitrailer_Base.et` (framework) |
| Fuel tank that refuels and burns | `SCR_FuelManagerComponent` in a slot (`m_sCargoComponent "SCR_FuelManagerComponent"` on the trailer), `SST_TankerDamageManagerComponent` with an `SST_TankerFuelHitZone` | `SST_Semitrailer_Tanker.et` |
| Rear tow hitch for a dolly | `SST_SemiTractorComponent` with `m_bTowHitch 1`, `SST_TowHitch.et` as child | `SST_Semitrailer_Base.et` (framework) |

### Wheels

A trailer wheel is a prefab with a `SST_TrailerWheelComponent`. The stock one is `SST_TrailerWheel.et`, the vanilla M923A1 rear wheel with its tyre hit zone and a hub. The wheels sit in slots of the trailer's `SlotManagerComponent`, one `EntitySlotInfo` per wheel, the way vanilla vehicles carry theirs:

```
SlotManagerComponent "{5BA4CFE569FEC603}" {
 Slots {
  EntitySlotInfo Wheel_R01 {
   Offset 0.915 -0.6 -8.925
   Prefab "{D553F41C315036F1}Prefabs/Vehicles/Wheeled/Semitrailer/Parts/SST_TrailerWheel.et"
  }
  EntitySlotInfo Wheel_L01 {
   Offset -0.915 -0.6 -8.925
   Angles 0 180 0
   Prefab "{D553F41C315036F1}Prefabs/Vehicles/Wheeled/Semitrailer/Parts/SST_TrailerWheel.et"
  }
 }
}
```

- `Offset` is the wheel centre in trailer space (the origin is the kingpin). The trailer takes its track and the place of its bogie from x and z of every wheel it finds. The height it stands at comes from `m_fAxleY` and `m_fWheelRadius` of the `SST_SemiTrailerComponent`, so keep the y of the offsets at `m_fAxleY`.
- `m_fWheelRadius` (trailer) and `m_fRadius` (wheel prefab) are the radius the wheel **stands and rolls on**, not the radius of the tyre mesh. Take the `Radius` from the wheel simulation of the truck the wheel belongs to: `0.57` for the M923A1 wheel (the default), `0.6` for the Ural-4320. With the mesh radius the tyre only touches the ground with the tips of its tread and looks as if it floats; vanilla trucks stand a few centimetres into their tyres the same way. For a scaled wheel multiply by the scale.
- Left wheels are turned around with `Angles 0 180 0`.
- The slots need no bones in the model and their names are free (`Wheel_L01` is the vanilla pattern).
- A child prefab of the trailer can give one slot another wheel prefab or move it, the other wheels stay as they are.
- Wheels that are child entities in the trailer prefab are found as well.
- Colliders of the trailer model around the wheels must not be fire geometry: the tyre brings its own (`UTM_FG_rim_*` of the vanilla wheel, `FireView`). A `VehicleFireView` box over the bogie catches the shots, and only the strip of tyre below it can be shot flat. The stock models give `UBX_bogie` the vanilla preset `Vehicle`: it collides with vehicles and characters, shots go through to the tyres.
- On a trailer with a damage manager: vanilla destroys whatever sits in the slots of a destroyed entity and deletes parts whose destruction handler has `m_bDeleteAfterParentDestroyed` set, which is the default. `SST_TrailerWheel.et` switches it off, so a wreck keeps its wheels (with destroyed tyres); the Ural wheels of SSTTExpanded (`SST_TrailerWheel_RU_L/R.et`) do the same. Wheels that are child entities are destroyed by `SST_TrailerDamageManagerComponent` the same way, and it repairs all of them together with the trailer.

### Load and suspension

A loaded trailer sits deeper in its springs and swings slower. In a curve it leans outwards, more with a heavy and high load. What counts as load: the cargo in the cargo slot (`m_fCargoMass`), the vehicles on a deck, the supplies in a supply box (`m_fSupplyMass`, 3 kg each), the fuel in a tank (`m_fFuelMass`, 0.74 kg per litre as in the vanilla jerrycan; `m_fCargoMass` is then the empty tank) and a semitrailer that sits on a dolly.

| Attribute | Default | What it does |
| --------- | ------- | ------------ |
| `m_fRatedLoad` | `20000` | Load the suspension is built for [kg]. If the deck (`m_fMaxMass`), the cargo or the supply box takes more, that counts instead. |
| `m_fLoadSink` | `0.6` | With the rated load the trailer sits this much deeper: part of the travel that is left above `m_fRestCompression`. |
| `m_fSupplyMass` | `3` | Mass of one supply [kg]. Vanilla supplies weigh nothing; the vanilla M923A1 takes 1500 and the real truck carries 4.5 t. |
| `m_fFuelMass` | `0.74` | Mass of one litre of fuel in a tank on the trailer [kg]. |
| `m_fCurveLean` | `1` | How much the trailer leans out of a curve. `1` = as its mass and the height of its load make it, `0` = not at all. |

Add-ons that put other loads on a trailer override `GetExtraLoadMass()` (what is on it now) and `GetRatedLoad()` (the most it takes).

### Vehicle deck

The "Load onto trailer" action is on every vehicle: the framework overrides the vanilla `Vehicle_Base.et` (and `VehicleSalvageActionEntity.et` for wrecks). It shows up next to a trailer with `SST_VehicleCarrierComponent` and puts the vehicle on the deck, front first. `SST_UnloadCarrierAction` at the rear takes the rearmost one off again.

A vehicle is only loaded when it is empty and its engine is off ("Turn its engine off first"). While it stands on the deck its engine can't be started: `SST_CarrierEngine.c` refuses the start in the vanilla `OnBeforeEngineStart` of the vehicle controller, for cars and helicopters. Other scripts can ask `SST_VehicleCarrierComponent.IsOnDeck(vehicle)`.

| Attribute | Default | What it does |
| --------- | ------- | ------------ |
| `m_fDeckY` | `0.52` | Deck height, trailer space [m] |
| `m_fDeckFront` / `m_fDeckRear` | `1.05` / `-10.7` | Usable deck, from behind the headboard to in front of the ramps [m] |
| `m_fMaxWidth` | `3.4` | Widest vehicle that is accepted [m] |
| `m_fRearOverhang` | `4` | How far the last vehicle may stick out behind the deck [m] |
| `m_fGap` | `0.3` | Gap between the vehicles [m] |
| `m_fLoadRange` | `25` | A vehicle has to be this close to the rear of the trailer [m] |
| `m_fMaxMass` | `30000` | Max load [kg] |
| `m_fMaxSpeed` | `1` | Max speed of the trailer for loading and unloading [m/s] |

On the deck a vehicle is not simulated (`SimulationState.COLLISION`, a child of the trailer) and only collides with characters: every collider that characters bump into gets the layer `CharCollide` instead of its own layers (`SetDeckLayers`), fire and view geometry stay. Players walk against it and can stand on it, shots hit it, AI sees it. Vehicles, the tractor too, go through it, for the same reason the trailer doesn't collide with vehicles on the driver's machine. Off the deck it gets its own layers back.

Loaded vehicles count into the trailer mass and can be strapped down with the trailer's straps. A trailer that loads from somewhere else than its rear end can inherit the component and override `DistanceToRamp` and `UnloadRearmost` (the Sd.Ah. 116 does that).

> Another mod that overrides `Vehicle_Base.et` too (the C-130 mod does) changes the same `additionalActions` list. Check in game that the actions of both mods show up on a vehicle when they are loaded together.

### Lashing chains

"Lash down with chains" holds the loads with four chains each instead of straps: from low on the front and the rear of the load across to the other side of the deck ahead of and behind it, so the two chains at each end cross like on a rail flatcar. They go to the nearest ring when the trailer has rings, and every chain has a turnbuckle. Chains work loose like straps, only slower (`m_fChainWear`, default `0.25`). The chain piece and the turnbuckle are `m_sChainPrefab` and `m_sTensionerPrefab` on `SST_CargoStrapComponent`; a piece is 0.5 m long along +Z from its origin and is stretched a little to fit.

### Destruction

Every trailer of SST and SSTTExpanded has a `SST_TrailerDamageManagerComponent`. The hull is a vanilla `SCR_VehicleHitZone` with the HP, damage reduction and threshold of the vanilla truck hull (`Wheeled_Truck_Base.et`, `Vehicle_Base.et`): 4000 HP, reduction 10, threshold 2. Explosive ×2.8, all other multipliers 0: bullets, fragments, collisions and fire do nothing, explosions (mines, rockets, charges) break it. With the vanilla ×0.33 an RPG-7 (PG-7VL) took 4 %: its blast brings 500–565 explosive damage to the trailer (server log, GM_Eden), ×2.8 − 10 = 1390–1570, so three hits destroy a trailer.

Explosions find their targets with a query around them. In a world whose terrain has no valid size ("SCR_MapEntity: Cannot get the size from terrain" in the log) that query finds nothing, so nothing takes explosion damage there; test on a vanilla world. The destruction handler has `m_bAllowHideWreck 0`: the trailer keeps its model.

Destroyed, the trailer
- gets burnt materials on the same models, like the tanker: `m_aWreckMaterials` gives a material for every material slot whose name contains `m_sMaterialName` (not case sensitive, `SST_Semitrailer` matches `SST_Semitrailer` and `SST_SemitrailerPaint`). It is used for the trailer model and for its parts without a damage manager of their own (tow hitch, fifth wheel). Wheels get `m_sWheelWreckMaterial` (vanilla M923A1 wreck wheel, on the Soviet trailers the Ural one), hubs `m_sHubWreckMaterial`, slots with "decal" in the name `m_sDecalWreckMaterial` (transparent). A model without a burnt material stays as it is; loads and lights are left alone,
- is dropped from its tractor,
- loses its wheels (destroyed tyres) and its load: the vehicles on the deck (`GetStrapLoads`) are destroyed, the supplies set to 0.

Repaired (game master), it gets the materials of its prefab back (MERDC, FIA paint): the remap is built from the `Materials` of the prefab's `MeshObject`, like vanilla `SCR_Global.GetModelAndRemapFromResource`. Vanilla puts the prefab model back with its default materials one frame after the repair (`SCR_DestructionBaseHandler.OnRepair`), so the paint goes on 100 ms later.

The burnt materials are copies of the tanker ones with the paint NMO of each model on `UV set 2` (`SST_SemitrailerWreck`, `SST_WheelHubWreck`, `SST_FifthWheelWreck`, `SST_TowHitchWreck` in SST; `SST_CarrierDeckWreck`, `SST_SupplyDeckWreck`, `SST_LowboyWreck`, `SST_DollyWreck` in SSTTExpanded). The tow hitch has one UV set, its material reads the NMO from it.

A child prefab that brings its own damage manager switches the inherited one off with `Enabled 0` on that component, as vanilla does for inherited damage managers (the emissive light entities of the BTR-70 and the Ural). The fuel trailers do that.

`m_bLogDamage` (category Debug, off by default) writes every hit into the server log, before and after the multipliers: `[SST] SST_Semitrailer_Base.et: EXPLOSIVE 1234 on Hull, hull 2766 / 4000`.

#### Mines

Pressure mines go off under the wheels of a towed trailer (`SST_TrailerMines.c`). Vanilla mines go off on a physics contact (`SCR_PressureTriggerComponent.EOnContact`); a trailer is posed by script and makes none. So the server checks every 100 ms the stretch each tyre rolled over since the last check (0.35 m to either side of the tyre contact point, so a fast trailer misses none) against the armed mines with the vanilla rule: the weight on one wheel (trailer mass / wheel count) has to reach the min. weight of the mine (150 kg for the AT mines, 10 kg for the AP mines), the mine has to be armed and its arming time over. The armed mines are kept in a list (in `SCR_PressureTriggerComponent.ActivateTrigger`, out in `DisarmTrigger`), so no world query is needed.

### Fuel tank

`SST_TankerDamageManagerComponent` is a `SST_TrailerDamageManagerComponent` (wreck, wheels, tractor as above) with the tank on top. The burnt tank and frame are `m_sTankWreckMaterial` and `m_sTrailerWreckMaterial` (slots `SST_Tank*`, `SST_Semitrailer*`); `m_aWreckMaterials` gives the rest (tow hitch).

The tank takes hits like the fuel tank of a vanilla truck. The fuel trailer has a hit zone `FuelTank` of the class `SST_TankerFuelHitZone`, an `SCR_FuelHitZone` with the values of the vanilla `FuelTank.conf` and `FuelTank_Truck.conf`: 450 HP, kinetic ×5. Hits make it leak; once it is destroyed, further hits go to the hull as incendiary damage (×0.1, incendiary hits ×8). The hull is an `SST_TankerHullHitZone` with the fire values of the vanilla `Vehicle_Base.et` hull. That is the vanilla `SCR_FlammableHitZone`, which shows its smoke and fire at one point (`m_vParticleOffset`); the same particles also come out at `m_aExtraParticleOffsets`. On the tanker these points are the three lids on top of the tank, so smoke and fire only come out of the lids. As on the vanilla vehicles, the damage manager has the repair smoke handling (`m_RepairConfig` with `RepairSmokeHandlingConfig.conf`), so after a repair the smoke goes down according to the health that is left. It starts to smoke, catches fire and burns down; destroyed with enough fuel in the tank, it bursts. The fuel node is in the vanilla fuel system in the `FuelTank` slot, and the hit zone finds it there by `m_iFuelTankID`. Both sides of the tank carry the vanilla repair actions for the hull (which also puts out a fire) and for the fuel tank (contexts `tank_repair_l`, `tank_repair_r`). Not taken over: the fire area damage and the burning fuel tank fire of `SCR_VehicleDamageManagerComponent`, because the trailer is not a vehicle.

In the Game Master a trailer is a system (`SCR_EditableSystemComponent`), and the vanilla tooltip of systems shows no armor. SSTTExpanded adds the armor and condition lines of the vehicle tooltip to the system tooltip (`Configs/Editor/Tooltips/EntityTooltips.conf`); they only show on entities with a damage manager. Every SST trailer has one, no vanilla system has one.

The tank model needs fire geometry that lies on the paint: `UTM_FG_tank` (trimesh, preset `FireView`), made from the tank faces of LOD2, like `UTM_FG_Fuel` of the vanilla `M923A1_Fuel_tank.xob`. The boxes `UBX_tank` and `UBX_tankbase` only collide with vehicles (preset `Vehicle`). As fire geometry they caught the shots away from the paint (11 cm in front of the upper sides, up to 43 cm above the shoulders), so no bullet hole showed.

---

### Game Master

A trailer is a system in the editor (`SCR_EditableSystemComponent`). Its context menu has:

- **Couple to truck** (`SST_CoupleTrailerContextAction`): couples the trailer to the nearest free truck whose fifth wheel is within 5 m of the kingpin (a dolly: its drawbar eye to a tow hook). Within 3 m the trailer slides onto the plate as it stands, further away it is lined up straight behind the truck. Added to the vanilla context actions with an override of `Configs/Editor/ActionLists/Context/TempEdit.conf`. The icons of load and of the straps are in `UI/Textures/Editor/SST_ContextAction_*` (load: the vanilla "get out" icon with the arrow turned around; unload uses the vanilla one).
- **Load onto trailer** on a vehicle (`SST_LoadOnCarrierContextAction`): puts it on the nearest vehicle trailer (carrier, lowboy), with the same rules as the players' "Load onto trailer" action: within 25 m of the ramps, empty, engine off, room and load left on the deck.
- **Strap down load**, **Strap down load (no visual straps)**, **Strap down load (can't come loose)**, **Lash down with chains**, **Release straps** (`SST_StrapContextAction`, `m_iMode` and `m_bRelease` like `SST_CargoStrapAction`): on the trailer or on a vehicle on its deck, for everything on the deck, while the train stands. They only show when there is something to do, like the actions at the sides of the trailer.
- **Unload from trailer** on a vehicle on a deck (`SST_UnloadFromCarrierContextAction`): like "Unload" at the ramps, only the rearmost vehicle and while the trailer stands. Its straps come off (`SST_CargoStrapComponent.ReleaseLoad`), the others stay on.
- The vanilla **Repair** action and the **fire, smoke and extinguish** actions, which vanilla only shows for vehicles: Repair on every trailer with a damage manager (all of them), fire and smoke on a trailer with a flammable hull (the fuel trailers). They are own entries in the same override (`SST_HealTrailerContextAction`, `SST_SetFireTrailerContextAction` in `SST_EditorContextActions.c`); a modded class of the vanilla actions is an unknown class when the vanilla config is loaded.

The context menu only lists actions that can be done right now: "Couple to truck" only shows with a free truck (an SST tractor) close enough, "Load onto trailer" only with a vehicle trailer that takes the vehicle, "Unload from trailer" only on the rearmost vehicle.

## Testing

1. Place the tractor and a trailer (Game Master → Systems → Steel's Trucks).
2. Drive the tractor backwards under the front of the trailer. The jaws lock when the kingpin is on the plate (slower than 1.5 m/s).
3. Check from the side that the trailer sits level on the plate. If it hangs too high or too low, correct `y` of `m_vFifthWheel`; if it couples too far forward or back, correct `z`.
4. Drive a full turn: trailer and cab must not cut into each other. If they do, move the fifth wheel back a little (smaller `z`) or lower `m_fMaxArticulation`.
5. Uncouple at the front left of the trailer and drive away. The trailer stays on its legs.
6. Destruction: lay an AT mine in front of a trailer wheel and tow the trailer over it, or hit the trailer with a rocket. The log shows every hit (`[SST] ...`). Destroyed, it is dropped from the truck and stays with burnt materials; Repair in the Game Master brings back its paint and tyres.

## Troubleshooting

| Problem                                      | Cause                                                                                                     |
| -------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Truck never couples                          | `SST_SemiTractorComponent` missing, or `m_bTowHitch` is on (then only dollies couple).                    |
| Trailer floats above or sinks into the truck | `m_vFifthWheel` `y` wrong.                                                                                |
| Fifth wheel model not visible                | Slot added to a new `SlotManagerComponent` instead of the truck's own one, or the prefab path is wrong.   |
| Tractor missing in the Game Master           | Not in an entity catalog (child prefabs need an entry), or the catalog override uses the wrong list GUID. |
| "Missing addon" when loading                 | The compat addon's dependencies are not loaded: framework and truck mod must be loaded too.               |
| No "Load onto trailer" on a vehicle          | The vehicle has none of the contexts the action sits on (`push_front`, `push_rear`, `hood_repair`, ...), or another mod's `Vehicle_Base.et` override replaced the action list. |
