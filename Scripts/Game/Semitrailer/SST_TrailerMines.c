// Pressure mines go off under the wheels of a towed semitrailer. Vanilla mines go off on a physics
// contact on the Mine layer (SCR_PressureTriggerComponent.EOnContact), a semitrailer is posed by
// script and makes none. So the server checks the ground each wheel rolled over against the armed
// mines, with the vanilla rule: the weight on one wheel (mass of the trailer / wheel count) has to
// reach the min. weight of the mine (AT mines 150 kg).
// The armed mines are kept in a list (armed in ActivateTrigger, out in DisarmTrigger, gone when they
// go off). A world query around the trailer is no option: it finds nothing in a world whose terrain
// has no valid size.

modded class SCR_PressureTriggerComponent
{
	protected static ref array<SCR_PressureTriggerComponent> s_aSST_Armed = {};

	//------------------------------------------------------------------------------------------------
	override void ActivateTrigger()
	{
		super.ActivateTrigger();

		// only the server arms (m_bActivated stays false on proxies)
		if (IsActivated() && !s_aSST_Armed.Contains(this))
			s_aSST_Armed.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override void DisarmTrigger()
	{
		super.DisarmTrigger();
		s_aSST_Armed.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: armed mines, without the ones that went off or got deleted
	static array<SCR_PressureTriggerComponent> SST_GetArmed()
	{
		for (int i = s_aSST_Armed.Count() - 1; i >= 0; i--)
		{
			SCR_PressureTriggerComponent mine = s_aSST_Armed[i];
			if (!mine || !mine.GetOwner() || mine.GetOwner().IsDeleted() || !mine.IsActivated())
				s_aSST_Armed.Remove(i);
		}

		return s_aSST_Armed;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a wheel with this much weight on it [kg] rolls over the mine. Same checks as EOnContact:
	//! armed, arming time over, not tried in the last MIN_DELAY, heavy enough. True if it goes off.
	bool SST_PressByWheel(float wheelMass)
	{
		if (!IsActivated())
			return false;

		float now = GetGame().GetWorld().GetWorldTime();
		if (now - m_fLastTryTime < MIN_DELAY)
			return false;

		m_fLastTryTime = now;

		SCR_PressureTriggerComponentClass data = SCR_PressureTriggerComponentClass.Cast(GetComponentData(GetOwner()));
		if (!data || wheelMass < data.GetMinWeight())
			return false;

		TriggerManuallyServer();
		return true;
	}
}

//------------------------------------------------------------------------------------------------
modded class SST_SemiTrailerComponent
{
	protected static const int SST_MINE_INTERVAL = 100;		// [ms]
	protected static const float SST_MINE_REACH = 0.35;		// tyre contact point to mine centre: half a tyre and a mine [m]
	protected static const float SST_MINE_HEIGHT = 0.6;		// mine this far above/below the contact point still counts [m]

	protected ref array<vector> m_aSST_WheelContacts = {};	// world, at the last check

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame() || !GetGame().InPlayMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(SST_CheckMines, SST_MINE_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(SST_CheckMines);

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the stretch every tyre rolled over since the last check, so a fast trailer misses none
	protected void SST_CheckMines()
	{
		IEntity owner = GetOwner();
		int count = GetWheelCount();

		// only a towed trailer rolls
		if (!owner || !m_Tractor || count == 0)
		{
			m_aSST_WheelContacts.Clear();
			return;
		}

		bool first = m_aSST_WheelContacts.Count() != count;
		if (first)
			m_aSST_WheelContacts.Clear();

		array<SCR_PressureTriggerComponent> mines = SCR_PressureTriggerComponent.SST_GetArmed();
		float wheelMass = GetMass() / count;

		for (int i = 0; i < count; i++)
		{
			vector contact = owner.CoordToParent(GetWheelLocal(i) - Vector(0, GetWheelRadiusAt(i), 0));
			if (first)
			{
				m_aSST_WheelContacts.Insert(contact);
				continue;
			}

			vector last = m_aSST_WheelContacts[i];
			m_aSST_WheelContacts[i] = contact;

			// standing or put somewhere else
			float dist = vector.Distance(contact, last);
			if (dist < 0.02 || dist > 10)
				continue;

			foreach (SCR_PressureTriggerComponent mine : mines)
			{
				if (mine && SST_IsOnTrack(mine.GetOwner().GetOrigin(), last, contact))
					mine.SST_PressByWheel(wheelMass);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Mine within the stretch from -> to (tyre contact points): flat distance and height
	protected bool SST_IsOnTrack(vector minePos, vector from, vector to)
	{
		vector seg = to - from;
		seg[1] = 0;
		vector rel = minePos - from;
		rel[1] = 0;

		float lenSq = seg.LengthSq();
		float t = 0;
		if (lenSq > 0.0001)
			t = Math.Clamp(vector.Dot(rel, seg) / lenSq, 0, 1);

		vector closest = from + (to - from) * t;
		if (vector.DistanceXZ(closest, minePos) > SST_MINE_REACH)
			return false;

		return Math.AbsFloat(closest[1] - minePos[1]) <= SST_MINE_HEIGHT;
	}
}
