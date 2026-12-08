// Front unit of a full trailer with a steered front axle (2-PN-4): an SST drawbar trailer that carries the
// platform, an SST semitrailer whose kingpin is the middle of the front axle. The platform carries the axle
// beam and the springs; the wheels are children of this front unit with SST_SteeredWheelComponent, they
// stay under the platform and turn with the drawbar. The platform is spawned with the front unit
// (m_sTrailerPrefab), only that platform goes on it, and it goes away together with it.

[ComponentEditorProps(category: "SST/Semitrailer", description: "Front unit of a full trailer, carries its platform")]
class SST_FrontAxleComponentClass : SST_SemiTractorComponentClass
{
}

class SST_FrontAxleComponent : SST_SemiTractorComponent
{
	protected static const int EJECT_WAIT_MS = 500;	// time for the people on the platform to get off
	protected static const int EJECT_TRIES = 6;

	//------------------------------------------------------------------------------------------------
	//! Only the platform of this trailer goes on the front unit
	override bool CanTow(IEntity trailer)
	{
		if (!trailer)
			return false;

		EntityPrefabData data = trailer.GetPrefabData();
		if (!data || data.GetPrefabName() != m_sTrailerPrefab)
			return false;

		return super.CanTow(trailer);
	}

	//------------------------------------------------------------------------------------------------
	//! The platform can't stand on its own, it goes together with the front unit
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().InPlayMode() && Replication.IsServer())
		{
			IEntity trailer = GetTrailer();
			if (trailer && !trailer.IsDeleted())
			{
				m_TrailerId = RplId.Invalid();
				ClearTrailer();
				DeletePlatform(trailer, 0);
			}
		}

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Who sits on the platform is its child and would be deleted with it: off with them first, on the
	//! spot, and the platform goes a moment later. Static, the front unit is already gone by then.
	protected static void DeletePlatform(IEntity platform, int tries)
	{
		if (!platform || platform.IsDeleted())
			return;

		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(platform.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (seats && seats.GetOccupantCount() > 0 && tries < EJECT_TRIES)
		{
			bool allOut;
			seats.EjectRandomOccupants(1, false, allOut, true);
			GetGame().GetCallqueue().CallLater(SST_FrontAxleComponent.DeletePlatform, EJECT_WAIT_MS, false, platform, tries + 1);
			return;
		}

		RplComponent.DeleteRplEntity(platform, false);
	}
}
