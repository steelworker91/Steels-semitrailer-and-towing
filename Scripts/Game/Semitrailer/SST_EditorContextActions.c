// Game master actions for trailers and for loading vehicles onto them. In the editor a trailer is a
// system (SCR_EditableSystemComponent), the vanilla repair and fire actions only show for vehicles (and
// characters), so trailers get their own entries of them (Configs/Editor/ActionLists/Context/TempEdit.conf).

//------------------------------------------------------------------------------------------------
//! Couples the trailer to the nearest free truck (or dolly) within m_fRadius
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_CoupleTrailerContextAction : SCR_SelectedEntitiesContextAction
{
	[Attribute("5", desc: "Max distance between the kingpin and the fifth wheel (drawbar eye and tow hook) [m]")]
	protected float m_fRadius;

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(selectedEntity.GetOwner().FindComponent(SST_SemiTrailerComponent));
		return trailer && !trailer.GetTractor();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		IEntity owner = selectedEntity.GetOwner();
		SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(owner.FindComponent(SST_SemiTrailerComponent));
		if (!trailer || trailer.GetTractor() || trailer.IsWrecked())
			return false;

		return SST_SemiTractorComponent.FindNearestTractor(owner, m_fRadius) != null;
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		IEntity owner = selectedEntity.GetOwner();
		SST_SemiTractorComponent tractor = SST_SemiTractorComponent.FindNearestTractor(owner, m_fRadius);
		if (tractor)
			tractor.Couple(owner);
	}
}

//------------------------------------------------------------------------------------------------
//! Puts the vehicle on the nearest vehicle trailer (carrier, lowboy), same rules as the "Load onto
//! trailer" action of the players (SST_VehicleCarrierComponent.GetBlockReason): within the load range
//! of the ramps, empty, engine off, room and load left on the deck
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_LoadOnCarrierContextAction : SCR_SelectedEntitiesContextAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		IEntity owner = selectedEntity.GetOwner();
		return Vehicle.Cast(owner) && !owner.GetParent() && !SST_VehicleCarrierComponent.GetAll().IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		string reason;
		return SST_VehicleCarrierComponent.FindCarrierFor(selectedEntity.GetOwner(), reason) != null;
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		IEntity owner = selectedEntity.GetOwner();
		string reason;
		SST_VehicleCarrierComponent carrier = SST_VehicleCarrierComponent.FindCarrierFor(owner, reason);
		if (carrier)
			carrier.Load(owner);
	}
}

//------------------------------------------------------------------------------------------------
//! Takes the vehicle off its trailer, like the "Unload" action at the ramps: only the rearmost one
//! (the others stand in its way), while the trailer stands. Its straps come off with it.
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_UnloadFromCarrierContextAction : SCR_SelectedEntitiesContextAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		return SST_VehicleCarrierComponent.IsOnDeck(selectedEntity.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		IEntity owner = selectedEntity.GetOwner();
		SST_VehicleCarrierComponent carrier = SST_VehicleCarrierComponent.FindCarrierOf(owner);
		return carrier && carrier.GetRearmostVehicle() == owner && carrier.IsStationary();
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		IEntity owner = selectedEntity.GetOwner();
		SST_VehicleCarrierComponent carrier = SST_VehicleCarrierComponent.FindCarrierOf(owner);
		if (!carrier || carrier.GetRearmostVehicle() != owner)
			return;

		SST_CargoStrapComponent straps = SST_CargoStrapComponent.Get(owner.GetParent());
		if (straps)
			straps.ReleaseLoad(owner);

		carrier.UnloadRearmost();
	}
}

//------------------------------------------------------------------------------------------------
//! The straps of a trailer, like "Strap down load" / "Release straps" at its sides: on the trailer or
//! on a vehicle on its deck, for everything on the deck, while the train stands
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_StrapContextAction : SCR_SelectedEntitiesContextAction
{
	[Attribute("0", UIWidgets.CheckBox, "Takes the straps off instead of putting them on")]
	protected bool m_bRelease;

	[Attribute("0", UIWidgets.ComboBox, "How the load is strapped", enums: { ParamEnum("Normal", "0"), ParamEnum("No visual straps", "1"), ParamEnum("Can't come loose", "2"), ParamEnum("Lashing chains", "3") })]
	protected int m_iMode;

	//------------------------------------------------------------------------------------------------
	//! The straps of the selected trailer, or of the trailer the selected load rides on
	protected SST_CargoStrapComponent GetStraps(SCR_EditableEntityComponent selectedEntity)
	{
		IEntity owner = selectedEntity.GetOwner();
		SST_CargoStrapComponent straps = SST_CargoStrapComponent.Get(owner);
		if (!straps)
			straps = SST_CargoStrapComponent.Get(owner.GetParent());

		return straps;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		SST_CargoStrapComponent straps = GetStraps(selectedEntity);
		if (!straps)
			return false;

		int loads, secured, inMode, stage;
		straps.GetModeStatus(m_iMode, loads, secured, inMode, stage);
		if (m_bRelease)
			return secured > 0;

		// same as the action at the sides: nothing to do while everything is strapped this way and tight
		return loads > 0 && (inMode < loads || stage > 0);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		SST_CargoStrapComponent straps = GetStraps(selectedEntity);
		return straps && straps.IsStationary();
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		SST_CargoStrapComponent straps = GetStraps(selectedEntity);
		if (!straps || !straps.IsStationary())
			return;

		if (m_bRelease)
			straps.ReleaseAll();
		else
			straps.SecureAll(m_iMode);
	}
}

//------------------------------------------------------------------------------------------------
//! Vanilla repair action, for trailers with a damage manager (fuel trailer). Subclass instead of a
//! modded class: a modded SCR_HealEntitiesContextAction was an unknown class in the vanilla config.
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_HealTrailerContextAction : SCR_HealEntitiesContextAction
{
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		IEntity owner = selectedEntity.GetOwner();
		return owner.FindComponent(SST_SemiTrailerComponent) && owner.FindComponent(SCR_DamageManagerComponent);
	}
}

//------------------------------------------------------------------------------------------------
//! Vanilla fire, smoke and extinguish actions, for trailers with a flammable hull
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class SST_SetFireTrailerContextAction : SCR_SetFireVehicleContextAction
{
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		IEntity owner = selectedEntity.GetOwner();
		if (!owner.FindComponent(SST_SemiTrailerComponent))
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(owner);
		return damage && SCR_FlammableHitZone.Cast(damage.GetDefaultHitZone());
	}
}
