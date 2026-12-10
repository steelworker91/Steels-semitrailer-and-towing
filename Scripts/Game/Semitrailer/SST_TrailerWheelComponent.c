// Trailer wheel. Rolls with the distance its trailer travels and can be moved up/down by the
// trailer suspension. It has the vanilla wheel hit zone; shot flat it gives the suspension a smaller
// radius and the train a rolling drag, like SCR_WheelHitZone does for the wheel simulation of a vehicle.

[ComponentEditorProps(category: "SST/Semitrailer", description: "Visual trailer wheel")]
class SST_TrailerWheelComponentClass : ScriptComponentClass
{
}

class SST_TrailerWheelComponent : ScriptComponent
{
	// A damage manager whose default hit zone is destroyed can't be healed any more: the server log shows
	// heal damage (HandleDamage HEALING, what a vanilla support station does), HitZone.SetHealth and
	// DamageManagerComponent.SetHealthScaled (false) all leave it at 0. So a trailer tyre stops at this
	// health while its trailer lives (SCR_WheelHitZone below). For the trailer it counts as destroyed
	// (radius, drag), and the game master "Heal" or a repair at the wheel brings it back.
	static const float SHREDDED_HEALTH = 1;

	[Attribute("0.6", UIWidgets.EditBox, "Rolling radius [m]")]
	protected float m_fRadius;

	[Attribute("0.9", UIWidgets.EditBox, "Radius multiplier of a punctured tyre (vanilla SCR_WheelHitZone default)")]
	protected float m_fPuncturedRadiusScale;

	[Attribute("0.8", UIWidgets.EditBox, "Radius multiplier of a destroyed tyre (vanilla SCR_WheelHitZone default)")]
	protected float m_fDestroyedRadiusScale;

	[Attribute("0.1", UIWidgets.EditBox, "Rolling drag of a punctured tyre (vanilla SCR_WheelHitZone default, Wheel_Truck.conf keeps it)")]
	protected float m_fPuncturedDrag;

	[Attribute("1", UIWidgets.EditBox, "Rolling drag of a destroyed tyre (vanilla SCR_WheelHitZone default, Wheel_Truck.conf keeps it)")]
	protected float m_fDestroyedDrag;

	protected DamageManagerComponent m_Damage;
	protected IEntity m_Body;		// what the wheel rolls along with: its trailer, else the root parent

	protected vector m_aBase[4];
	protected bool m_bBaseSet;
	protected vector m_vLastPos;
	protected bool m_bLastSet;
	protected float m_fAngle;
	protected float m_fSuspOffset;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	//! Damage state of the tyre, UNDAMAGED without a hit zone
	protected EDamageState GetTyreState()
	{
		if (!m_Damage)
			m_Damage = DamageManagerComponent.Cast(GetOwner().FindComponent(DamageManagerComponent));

		if (!m_Damage)
			return EDamageState.UNDAMAGED;

		HitZone hitZone = m_Damage.GetDefaultHitZone();
		if (!hitZone)
			return EDamageState.UNDAMAGED;

		EDamageState state = hitZone.GetDamageState();
		if (state != EDamageState.UNDAMAGED && hitZone.GetHealth() <= SHREDDED_HEALTH)
			return EDamageState.DESTROYED;

		return state;
	}

	//------------------------------------------------------------------------------------------------
	//! A destroyed trailer takes its wheels with it for good (SST_TrailerDamageManagerComponent.DestroyWheels)
	static bool IsTrailerDestroyed(IEntity wheel)
	{
		if (!wheel)
			return false;

		SST_SemiTrailerComponent trailer = SST_SemiTractorComponent.FindTrailerOf(wheel.GetParent());
		if (!trailer)
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(trailer.GetOwner());
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	float GetRadiusScale()
	{
		EDamageState state = GetTyreState();
		if (state == EDamageState.DESTROYED)
			return m_fDestroyedRadiusScale;

		if (state == SCR_EWheelDamageState.PUNCTURED)
			return m_fPuncturedRadiusScale;

		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Rolling drag of the tyre as vanilla gives it to a damaged wheel (WheelSetRollingDrag), 0 intact
	float GetRollingDrag()
	{
		EDamageState state = GetTyreState();
		if (state == EDamageState.DESTROYED)
			return m_fDestroyedDrag;

		if (state == SCR_EWheelDamageState.PUNCTURED)
			return m_fPuncturedDrag;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Offset of the wheel centre from its rest position, in parent space [m]
	void SetSuspensionOffset(float offset)
	{
		m_fSuspOffset = offset;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		// a coupled trailer hangs below its tractor, the root parent would be the truck
		if (!m_Body)
		{
			SST_SemiTrailerComponent trailer = SST_SemiTractorComponent.FindTrailerOf(owner.GetParent());
			if (trailer)
				m_Body = trailer.GetOwner();
		}

		IEntity root = m_Body;
		if (!root)
			root = owner.GetRootParent();

		if (!root || root == owner || m_fRadius <= 0.01)
			return;

		if (!m_bBaseSet)
		{
			owner.GetLocalTransform(m_aBase);
			m_bBaseSet = true;
		}

		vector pos = root.GetOrigin();
		if (!m_bLastSet)
		{
			m_vLastPos = pos;
			m_bLastSet = true;
			return;
		}

		vector delta = pos - m_vLastPos;
		m_vLastPos = pos;
		if (delta.LengthSq() > 4) // teleported
			return;

		float dist = vector.Dot(delta, root.GetTransformAxis(2));

		// left side wheels are mounted turned around
		vector baseFwd = m_aBase[2];
		float side = 1;
		if (baseFwd[2] < 0)
			side = -1;

		m_fAngle += side * dist / m_fRadius;
		if (m_fAngle > Math.PI2 || m_fAngle < -Math.PI2)
			m_fAngle = Math.Repeat(m_fAngle, Math.PI2);

		float c = Math.Cos(m_fAngle);
		float s = Math.Sin(m_fAngle);

		vector mat[4];
		mat[0] = m_aBase[0];
		mat[1] = m_aBase[1] * c + m_aBase[2] * s;
		mat[2] = m_aBase[2] * c - m_aBase[1] * s;
		mat[3] = m_aBase[3] + Vector(0, m_fSuspOffset, 0);
		owner.SetLocalTransform(mat);
	}
}

//------------------------------------------------------------------------------------------------
//! Trailer tyres stop at SST_TrailerWheelComponent.SHREDDED_HEALTH instead of being destroyed, as long
//! as their trailer lives. Other wheels are left alone.
modded class SCR_WheelHitZone
{
	protected int m_iSSTTrailerWheel = -1;	// -1 not checked yet, 0 no, 1 a trailer wheel

	//------------------------------------------------------------------------------------------------
	override float ComputeEffectiveDamage(notnull BaseDamageContext damageContext, bool isDOT)
	{
		float damage = super.ComputeEffectiveDamage(damageContext, isDOT);
		if (damage <= 0 || !IsSSTTrailerWheel())
			return damage;

		float floor = SST_TrailerWheelComponent.SHREDDED_HEALTH;
		float health = GetHealth();
		if (health - damage >= floor || SST_TrailerWheelComponent.IsTrailerDestroyed(GetOwner()))
			return damage;

		return Math.Max(health - floor, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSSTTrailerWheel()
	{
		if (m_iSSTTrailerWheel < 0)
		{
			m_iSSTTrailerWheel = 0;
			IEntity owner = GetOwner();
			if (owner && owner.FindComponent(SST_TrailerWheelComponent))
				m_iSSTTrailerWheel = 1;
		}

		return m_iSSTTrailerWheel == 1;
	}
}
