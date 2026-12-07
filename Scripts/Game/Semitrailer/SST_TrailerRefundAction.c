// Decommission for trailers and dollies: the vanilla refund action of the vehicles
// (SCR_ResourceEntityRefundAction, Vehicle_Base.et at "hood_front") at the "coupling" context.
// Vanilla deletes the entity with everything that hangs on it, so it is refused while the trailer
// is coupled, tows something or carries a load. Price and depot work as for vanilla vehicles: the
// trailer needs an entry in the vehicle catalog of its faction, the CAMPAIGN budget is the price.

class SST_TrailerRefundAction : SCR_ResourceEntityRefundAction
{
	//------------------------------------------------------------------------------------------------
	//! Why the trailer can't be decommissioned now, empty if it can
	static string GetBlockReason(IEntity trailer)
	{
		SST_SemiTrailerComponent comp = SST_SemiTrailerComponent.Cast(trailer.FindComponent(SST_SemiTrailerComponent));
		if (!comp)
			return string.Empty;

		if (comp.GetTractor())
			return "Uncouple it first";

		if (comp.GetTowedTrailer())
			return "Uncouple the trailer on it first";

		SST_VehicleCarrierComponent carrier = SST_VehicleCarrierComponent.Cast(trailer.FindComponent(SST_VehicleCarrierComponent));
		if (carrier && carrier.GetLoadedCount() > 0)
			return "Unload the vehicles first";

		array<IEntity> loads = {};
		comp.GetStrapLoads(loads);
		if (!loads.IsEmpty())
			return "Unload it first";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	override event bool CanBePerformedScript(IEntity user)
	{
		string reason = GetBlockReason(GetOwner());
		if (!reason.IsEmpty())
		{
			SetCannotPerformReason(reason);
			return false;
		}

		return super.CanBePerformedScript(user);
	}

	//------------------------------------------------------------------------------------------------
	//! The server checks again, it may know of a coupling the player's machine doesn't have yet
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!GetBlockReason(pOwnerEntity).IsEmpty())
			return;

		super.PerformAction(pOwnerEntity, pUserEntity);
	}
}
