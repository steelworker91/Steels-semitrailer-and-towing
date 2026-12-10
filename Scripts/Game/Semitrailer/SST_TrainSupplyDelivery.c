// Conflict: XP for supplies delivered with a road train.
// Vanilla gives XP for supplies a player loaded into a vehicle and unloads in another base at least
// 200 m away (SCR_CampaignNetworkComponent: SUPPLIES_DELIVERED, amount / 100). It only remembers the
// last container a player loaded (m_LastLoadedComponent). In a road train with several supply
// trailers, loading the second one made vanilla forget the first, and unloading the first gave nothing.
// Here the containers of a train that vanilla forgot are remembered too, each with where and how much
// was loaded. Unloading one of them goes through the vanilla reward with the same rules (distance, base,
// assistant), so a train pays for every supply it brings, like the same supplies brought by single trucks.

class SST_LoadedSupplies
{
	vector m_vAt;
	float m_fAmount;
}

modded class SCR_CampaignNetworkComponent
{
	protected ref map<SCR_ResourceComponent, ref SST_LoadedSupplies> m_mSSTLoaded;
	protected bool m_bSSTLoading;

	//------------------------------------------------------------------------------------------------
	//! Supplies on a trailer, or in a vehicle that tows one
	protected static bool IsSSTTrainSupplies(SCR_ResourceComponent resources)
	{
		IEntity owner = resources.GetOwner();
		if (!owner)
			return false;

		if (SST_SemiTractorComponent.FindTrailerOf(owner))
			return true;

		IEntity vehicle = SCR_EntityHelper.GetMainParent(owner, true);
		if (!vehicle)
			return false;

		SST_SemiTractorComponent tractor = SST_SemiTractorComponent.Cast(vehicle.FindComponent(SST_SemiTractorComponent));
		return tractor && tractor.GetTrailer();
	}

	//------------------------------------------------------------------------------------------------
	bool HasSSTLoad(SCR_ResourceComponent resources)
	{
		return m_mSSTLoaded && resources && m_mSSTLoaded.Contains(resources);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnSuppliesLoaded(vector position, float amount, notnull SCR_ResourceComponent resourceComponentTo)
	{
		SCR_ResourceComponent previous = m_LastLoadedComponent;
		vector previousAt = m_vLastLoadedAt;
		float previousAmount = m_fLoadedSupplyAmount;

		// vanilla resets its last load in there, our list stays
		m_bSSTLoading = true;
		super.OnSuppliesLoaded(position, amount, resourceComponentTo);
		m_bSSTLoading = false;

		// the container vanilla just forgot
		if (previous && previous != m_LastLoadedComponent && previousAt != vector.Zero && IsSSTTrainSupplies(previous))
		{
			if (!m_mSSTLoaded)
				m_mSSTLoaded = new map<SCR_ResourceComponent, ref SST_LoadedSupplies>();

			SST_LoadedSupplies load = new SST_LoadedSupplies();
			load.m_vAt = previousAt;
			load.m_fAmount = previousAmount;
			m_mSSTLoaded.Set(previous, load);
		}

		// the one loaded now is vanilla's last again
		if (m_mSSTLoaded && m_LastLoadedComponent)
			m_mSSTLoaded.Remove(m_LastLoadedComponent);

		CleanSSTLoads();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnSuppliesUnloaded(vector position, float amount, int playerId, notnull SCR_ResourceComponent resourceComponentFrom, int assistantId = 0)
	{
		if (resourceComponentFrom != m_LastLoadedComponent && HasSSTLoad(resourceComponentFrom))
		{
			// the vanilla reward with this container as the last loaded one, then vanilla's back
			SST_LoadedSupplies load = m_mSSTLoaded.Get(resourceComponentFrom);
			SCR_ResourceComponent last = m_LastLoadedComponent;
			vector lastAt = m_vLastLoadedAt;
			float lastAmount = m_fLoadedSupplyAmount;

			m_LastLoadedComponent = resourceComponentFrom;
			m_vLastLoadedAt = load.m_vAt;
			m_fLoadedSupplyAmount = load.m_fAmount;

			super.OnSuppliesUnloaded(position, amount, playerId, resourceComponentFrom, assistantId);

			load.m_fAmount = m_fLoadedSupplyAmount;
			m_LastLoadedComponent = last;
			m_vLastLoadedAt = lastAt;
			m_fLoadedSupplyAmount = lastAmount;
			return;
		}

		// another player loaded it: vanilla finds him by his last load, we by his list
		if (resourceComponentFrom != m_LastLoadedComponent && PassToSSTLoader(position, amount, playerId, resourceComponentFrom))
			return;

		super.OnSuppliesUnloaded(position, amount, playerId, resourceComponentFrom, assistantId);
	}

	//------------------------------------------------------------------------------------------------
	//! Only when nobody has it as his last load, vanilla goes first
	protected bool PassToSSTLoader(vector position, float amount, int playerId, SCR_ResourceComponent resources)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);

		SCR_CampaignNetworkComponent loader;
		int loaderId;
		foreach (int id : ids)
		{
			PlayerController controller = players.GetPlayerController(id);
			if (!controller)
				continue;

			SCR_CampaignNetworkComponent network = SCR_CampaignNetworkComponent.Cast(controller.FindComponent(SCR_CampaignNetworkComponent));
			if (!network)
				continue;

			if (network.GetLastLoadedComponent() == resources)
				return false;

			if (!loader && network != this && network.HasSSTLoad(resources))
			{
				loader = network;
				loaderId = id;
			}
		}

		if (!loader)
			return false;

		loader.OnSuppliesUnloaded(position, amount, loaderId, resources, playerId);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Deleted trailers out, and never more than a train has links
	protected void CleanSSTLoads()
	{
		if (!m_mSSTLoaded)
			return;

		for (int i = m_mSSTLoaded.Count() - 1; i >= 0; i--)
		{
			if (!m_mSSTLoaded.GetKey(i))
				m_mSSTLoaded.RemoveElement(i);
		}

		while (m_mSSTLoaded.Count() > SST_SemiTractorComponent.MAX_CHAIN)
		{
			m_mSSTLoaded.RemoveElement(0);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void ResetSavedSupplies()
	{
		super.ResetSavedSupplies();

		// death resets everything, a load of orphan supplies only vanilla's last one
		if (!m_bSSTLoading && m_mSSTLoaded)
			m_mSSTLoaded.Clear();
	}
}
