// Fuel tank hit zone of the fuel semitrailer, works like the fuel tank of a vanilla truck: hits make it
// leak, destroyed it passes further hits as incendiary damage to the hull (see the tanker prefab).
// The hit zone sits on the trailer, where the tank colliders are. The fuel node is in the vanilla fuel
// system in the FuelTank slot, a child entity, so it's looked up there instead of on the owner.
class SST_TankerFuelHitZone : SCR_FuelHitZone
{
	//------------------------------------------------------------------------------------------------
	override void SetFuelNodeID(int fuelNodeID)
	{
		m_iFuelTankID = fuelNodeID;
		m_FuelTank = FindFuelNode();
		UpdateFuelTankState();
	}

	//------------------------------------------------------------------------------------------------
	// The slot entity can come after the hit zone init (and later on joining clients)
	override void UpdateFuelTankState()
	{
		if (!m_FuelTank)
			m_FuelTank = FindFuelNode();

		super.UpdateFuelTankState();
	}

	//------------------------------------------------------------------------------------------------
	override SCR_FuelNode GetFuelTank()
	{
		if (!m_FuelTank)
			m_FuelTank = FindFuelNode();

		return m_FuelTank;
	}

	//------------------------------------------------------------------------------------------------
	//! The cargo hit zone of the vanilla fuel system already counts this fuel for the explosion
	override float GetSecondaryExplosionScale()
	{
		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_FuelNode FindFuelNode()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return null;

		array<BaseFuelNode> nodes = {};
		IEntity child = owner.GetChildren();
		while (child)
		{
			FuelManagerComponent fuelManager = FuelManagerComponent.Cast(child.FindComponent(FuelManagerComponent));
			if (fuelManager)
			{
				nodes.Clear();
				fuelManager.GetFuelNodesList(nodes);
				foreach (BaseFuelNode node : nodes)
				{
					SCR_FuelNode scrNode = SCR_FuelNode.Cast(node);
					if (scrNode && scrNode.GetFuelTankID() == m_iFuelTankID)
						return scrNode;
				}
			}

			child = child.GetSibling();
		}

		return null;
	}
}
