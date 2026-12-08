// Seats on the load area of a trailer (2-PN-4: on the wheel niche boxes), only for an empty trailer.
// - No getting in while supplies are aboard. Players: the get in action asks GetBlockReason (SST_GetSupplyFill is
//   replicated). AI: the server closes the compartments, AI looks at IsCompartmentAccessible.
// - Supplies come aboard while someone sits (game master, a delivery, a load the vanilla check missed):
//   he gets off beside his seat, through its door, as with "Get out".
// - Upside down (tilted past m_fFallOutDot) everybody falls out where he is, like from a jeep without a roof.
// - A character the game master drops or places on the load area takes a free seat (FindAt, used by
//   SST_EditorCharacterSeats.c), as vanilla does for a character dropped on a vehicle.
// The vanilla m_bBlockSuppliesIfOccupied on the compartment manager stays on, it stops a player loading
// supplies while someone sits.
// Checks run on the server; GetBlockReason on every machine.

[ComponentEditorProps(category: "SST/Semitrailer", description: "Seats on the load area, only while it carries no supplies")]
class SST_CargoSeatsComponentClass : ScriptComponentClass
{
}

class SST_CargoSeatsComponent : ScriptComponent
{
	[Attribute("0.5", UIWidgets.EditBox, "How often the server looks at supplies and attitude (s)")]
	protected float m_fCheckInterval;

	[Attribute("0", UIWidgets.EditBox, "Everybody falls out once the trailer's up axis points up less than this (dot with world up): 0 = tilted past 90 degrees")]
	protected float m_fFallOutDot;

	protected static const float DROP_MARGIN = 0.3;	// around the cargo box, where the game master's drop still counts [m]

	protected static ref array<SST_CargoSeatsComponent> s_aAll = {};

	protected SCR_BaseCompartmentManagerComponent m_Seats;
	protected SST_SemiTrailerComponent m_Trailer;
	protected bool m_bClosed;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_Seats = SCR_BaseCompartmentManagerComponent.Cast(owner.FindComponent(SCR_BaseCompartmentManagerComponent));
		m_Trailer = SST_SemiTrailerComponent.Cast(owner.FindComponent(SST_SemiTrailerComponent));

		if (m_Seats && GetGame() && GetGame().InPlayMode() && Replication.IsServer())
		{
			s_aAll.Insert(this);
			GetGame().GetCallqueue().CallLater(Check, (int)(m_fCheckInterval * 1000), true);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Check);

		s_aAll.RemoveItem(this);
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the trailer whose load area (cargo box of SST_SemiTrailerComponent and a margin) holds this point
	static SST_CargoSeatsComponent FindAt(vector pos)
	{
		foreach (SST_CargoSeatsComponent seats : s_aAll)
		{
			if (seats && seats.m_Trailer && seats.HoldsPoint(pos))
				return seats;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HoldsPoint(vector pos)
	{
		vector local = GetOwner().CoordToLocal(pos) - m_Trailer.GetCargoCenter();
		vector half = m_Trailer.GetCargoSize() * 0.5;
		for (int i = 0; i < 3; i++)
		{
			if (Math.AbsFloat(local[i]) > half[i] + DROP_MARGIN)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Why nobody may sit down now, empty if he may (every machine)
	string GetBlockReason()
	{
		if (m_Trailer && m_Trailer.SST_GetSupplyFill() > 0)
			return "#AR-UserAction_SeatOccupied";

		if (IsUpsideDown())
			return "#AR-UserAction_SeatObstructed";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsUpsideDown()
	{
		vector mat[4];
		GetOwner().GetWorldTransform(mat);
		return mat[1][1] < m_fFallOutDot;
	}

	//------------------------------------------------------------------------------------------------
	//! Server
	protected void Check()
	{
		bool closed = m_Trailer && m_Trailer.SST_GetSupplyFill() > 0;
		array<BaseCompartmentSlot> compartments = {};
		m_Seats.GetCompartments(compartments);

		if (closed != m_bClosed)
		{
			m_bClosed = closed;
			foreach (BaseCompartmentSlot compartment : compartments)
			{
				compartment.SetCompartmentAccessible(!closed);
			}
		}

		if (m_Seats.GetOccupantCount() == 0)
			return;

		if (IsUpsideDown())
		{
			bool allOut;
			m_Seats.EjectRandomOccupants(1, false, allOut, true);
			return;
		}

		if (!closed)
			return;

		foreach (BaseCompartmentSlot compartment : compartments)
		{
			GetOffBeside(compartment);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Out through the door of his seat; the dead and the unconscious are put down where they sit
	protected void GetOffBeside(BaseCompartmentSlot compartment)
	{
		ChimeraCharacter man = ChimeraCharacter.Cast(compartment.GetOccupant());
		if (!man)
			return;

		CompartmentAccessComponent access = man.GetCompartmentAccessComponent();
		if (!access || access.IsGettingIn() || access.IsGettingOut())
			return;

		CharacterControllerComponent controller = man.GetCharacterController();
		if (controller && controller.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			bool putDown;
			compartment.EjectOccupant(true, false, putDown, true);
			return;
		}

		access.GetOutVehicle(EGetOutType.TELEPORT, compartment.PickDoorIndexForPoint(man.GetOrigin()), ECloseDoorAfterActions.INVALID, false);
	}
}

//------------------------------------------------------------------------------------------------
//! Get in on a trailer seat only while SST_CargoSeatsComponent allows it
modded class SCR_GetInUserAction
{
	protected SST_CargoSeatsComponent m_SST_Seats;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		if (pOwnerEntity)
			m_SST_Seats = SST_CargoSeatsComponent.Cast(pOwnerEntity.FindComponent(SST_CargoSeatsComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (m_SST_Seats)
		{
			string reason = m_SST_Seats.GetBlockReason();
			if (!reason.IsEmpty())
			{
				SetCannotPerformReason(reason);
				return false;
			}
		}

		return super.CanBePerformedScript(user);
	}
}
