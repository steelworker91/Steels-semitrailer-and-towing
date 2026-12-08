// Game master and the seats on a trailer (SST_CargoSeatsComponent, 2-PN-4).
// - A character the game master drops or places on the load area takes a free seat, as vanilla puts a
//   character dropped on a vehicle into it (SCR_EditableCharacterComponent.OnParentEntityChanged). The trailer
//   is a system in the editor, not a vehicle, so vanilla offers no drop target; the drop point decides here.
//   No seat when the seats are closed (supplies), all are taken, or the trailer is of a hostile faction.
// - GetVehicle: the seats are on the platform, which has no editable component. Vanilla SetTransform takes
//   GetVehicle().GetOwner() without a check (moving a seated character out as game master): the editable
//   entity that tows the platform stands in for it (the 2-PN-4's front unit).
// Server, like the vanilla parts.
modded class SCR_EditableCharacterComponent
{
	protected static const int SST_SEAT_DELAY_MS = 300;	// after the move or the spawn has gone through

	//------------------------------------------------------------------------------------------------
	override SCR_EditableEntityComponent GetVehicle()
	{
		SCR_EditableEntityComponent vehicle = super.GetVehicle();
		if (vehicle)
			return vehicle;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(GetOwner().FindComponent(SCR_CompartmentAccessComponent));
		if (!access)
			return null;

		IEntity entity = access.GetVehicle();
		if (!entity || !entity.FindComponent(SST_CargoSeatsComponent))
			return null;

		SST_SemiTrailerComponent trailer = SST_SemiTractorComponent.FindTrailerOf(entity);
		if (!trailer)
			return null;

		return SCR_EditableEntityComponent.GetEditableEntity(trailer.GetTractor());
	}

	//------------------------------------------------------------------------------------------------
	override bool SetTransform(vector transform[4], bool changedByUser = false)
	{
		bool done = super.SetTransform(transform, changedByUser);
		if (changedByUser && IsServer())
			SST_SeatLater(transform[3]);

		return done;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_EditableEntityComponent EOnEditorPlace(out SCR_EditableEntityComponent parent, SCR_EditableEntityComponent recipient, EEditorPlacingFlags flags, bool isQueue, int playerID = 0)
	{
		SCR_EditableEntityComponent placed = super.EOnEditorPlace(parent, recipient, flags, isQueue, playerID);
		if (IsServer())
			SST_SeatLater(GetOwner().GetOrigin());

		return placed;
	}

	//------------------------------------------------------------------------------------------------
	protected void SST_SeatLater(vector pos)
	{
		SST_CargoSeatsComponent seats = SST_CargoSeatsComponent.FindAt(pos);
		if (seats)
			GetGame().GetCallqueue().CallLater(SST_TakeSeat, SST_SEAT_DELAY_MS, false, seats.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	protected void SST_TakeSeat(IEntity platform)
	{
		IEntity owner = GetOwner();
		if (!owner || owner.IsDeleted() || !platform || platform.IsDeleted() || IsDestroyed())
			return;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(owner.FindComponent(SCR_CompartmentAccessComponent));
		if (!access || access.IsInCompartment())
			return;

		// like vanilla: nobody gets into a vehicle of a hostile faction
		Faction faction = GetFaction();
		FactionAffiliationComponent platformFaction = FactionAffiliationComponent.Cast(platform.FindComponent(FactionAffiliationComponent));
		if (faction && platformFaction && platformFaction.GetAffiliatedFaction() && faction.IsFactionEnemy(platformFaction.GetAffiliatedFaction()))
			return;

		ChimeraWorld world = GetGame().GetWorld();
		if (access.MoveInVehicle(platform, ECompartmentType.CARGO, world.IsGameTimePaused()))
			UpdateCompartment(platform);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(SST_TakeSeat);

		super.OnDelete(owner);
	}
}
