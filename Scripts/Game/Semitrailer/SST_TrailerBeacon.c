// Rotating beacons on a trailer (lowbed). The switch is on the trailer and replicated, every machine
// shows its beacons itself: emissive glass and two spot lights per beacon that turn round, like the
// two reflectors of a real rotating beacon. Vanilla has no rotating light, the colour and brightness
// are the ones of the vanilla hazard light (VehicleLight_Hazard_Base.et).

[ComponentEditorProps(category: "SST/Semitrailer", description: "Switch of the rotating beacons (SST_BeaconComponent children)")]
class SST_TrailerBeaconComponentClass : ScriptComponentClass
{
}

class SST_TrailerBeaconComponent : ScriptComponent
{
	[RplProp()]
	protected bool m_bOn;

	//------------------------------------------------------------------------------------------------
	bool IsOn()
	{
		return m_bOn;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only
	void SetOn(bool on)
	{
		if (!Replication.IsServer() || m_bOn == on)
			return;

		m_bOn = on;
		Replication.BumpMe();
	}
}

//------------------------------------------------------------------------------------------------
[ComponentEditorProps(category: "SST/Semitrailer", description: "Rotating beacon, shown while the SST_TrailerBeaconComponent of its trailer is on")]
class SST_BeaconComponentClass : ScriptComponentClass
{
}

class SST_BeaconComponent : ScriptComponent
{
	[Attribute("1 0.439 0", UIWidgets.ColorPicker, "Light colour (vanilla hazard light)")]
	protected vector m_vColor;

	[Attribute("2", UIWidgets.EditBox, "Light value LV (vanilla hazard light)")]
	protected float m_fLV;

	[Attribute("12", UIWidgets.EditBox, "Reach of the light [m]")]
	protected float m_fRadius;

	[Attribute("50", UIWidgets.EditBox, "Cone of one reflector [deg]")]
	protected float m_fConeAngle;

	[Attribute("1", UIWidgets.EditBox, "Turns per second, two reflectors give two flashes per turn")]
	protected float m_fTurnsPerSecond;

	[Attribute("0 0.14 0", UIWidgets.Coords, "Light source above the origin of the beacon, in the space of its parent (scale included) [m]")]
	protected vector m_vLightOffset;

	[Attribute("HazardBeacon_01_glass", UIWidgets.EditBox, "Material slot of the glass")]
	protected string m_sGlassSlot;

	[Attribute("HazardBeacon_01_light", UIWidgets.EditBox, "Material slot of the bulb")]
	protected string m_sBulbSlot;

	[Attribute("", UIWidgets.ResourceNamePicker, "Glass while on", params: "emat")]
	protected ResourceName m_sGlassOn;

	[Attribute("", UIWidgets.ResourceNamePicker, "Glass while off", params: "emat")]
	protected ResourceName m_sGlassOff;

	[Attribute("", UIWidgets.ResourceNamePicker, "Bulb while on", params: "emat")]
	protected ResourceName m_sBulbOn;

	[Attribute("", UIWidgets.ResourceNamePicker, "Bulb while off", params: "emat")]
	protected ResourceName m_sBulbOff;

	protected SST_TrailerBeaconComponent m_Switch;
	protected SST_SemiTrailerComponent m_Trailer;
	protected ref array<LightEntity> m_aLights = {};
	protected bool m_bShown;
	protected bool m_bLooked;
	protected float m_fAngle;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame() || !GetGame().InPlayMode() || System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		DeleteLights();
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bLooked)
		{
			m_bLooked = true;
			IEntity parent = owner.GetParent();
			if (parent)
			{
				m_Switch = SST_TrailerBeaconComponent.Cast(parent.FindComponent(SST_TrailerBeaconComponent));
				m_Trailer = SST_SemiTrailerComponent.Cast(parent.FindComponent(SST_SemiTrailerComponent));
			}
		}

		bool on = m_Switch && m_Switch.IsOn() && !(m_Trailer && m_Trailer.IsWrecked());
		if (on != m_bShown)
			Show(owner, on);

		if (!on)
			return;

		m_fAngle += timeSlice * m_fTurnsPerSecond * Math.PI2;
		if (m_fAngle > Math.PI2)
			m_fAngle = Math.Repeat(m_fAngle, Math.PI2);

		Turn(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void Show(IEntity owner, bool on)
	{
		m_bShown = on;
		SetMaterials(owner, on);

		if (on && m_aLights.IsEmpty())
			CreateLights(owner);

		foreach (LightEntity light : m_aLights)
		{
			if (light)
				light.SetEnabled(on);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetMaterials(IEntity owner, bool on)
	{
		VObject obj = owner.GetVObject();
		if (!obj)
			return;

		ResourceName glass = m_sGlassOff;
		ResourceName bulb = m_sBulbOff;
		if (on)
		{
			glass = m_sGlassOn;
			bulb = m_sBulbOn;
		}

		string remap = string.Empty;
		if (!glass.IsEmpty())
			remap += string.Format("$remap '%1' '%2';", m_sGlassSlot, glass);

		if (!bulb.IsEmpty())
			remap += string.Format("$remap '%1' '%2';", m_sBulbSlot, bulb);

		owner.SetObject(obj, remap);
		owner.Update();
	}

	//------------------------------------------------------------------------------------------------
	//! Two spots back to back, children of the trailer so the scale of the beacon model stays out
	protected void CreateLights(IEntity owner)
	{
		IEntity parent = owner.GetParent();
		if (!parent)
			return;

		for (int i = 0; i < 2; i++)
		{
			LightEntity light = LightEntity.CreateLight(LightType.SPOT, 0, m_fRadius, Color.FromVector(m_vColor), m_fLV, owner.GetOrigin());
			if (!light)
				continue;

			parent.AddChild(light, -1, EAddChildFlags.AUTO_TRANSFORM | EAddChildFlags.RECALC_LOCAL_TRANSFORM);
			light.SetConeAngle(m_fConeAngle);
			light.SetCastShadow(false);
			light.SetIntensityEVClip(-10);	// vanilla hazard light: ClipEV -10, seen in daylight too
			light.SetLensFlareType(LightLensFlareType.Disabled);
			m_aLights.Insert(light);
		}

		Turn(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void Turn(IEntity owner)
	{
		vector base[4];
		owner.GetLocalTransform(base);
		vector pos = base[3] + m_vLightOffset;

		foreach (int i, LightEntity light : m_aLights)
		{
			if (!light)
				continue;

			float angle = m_fAngle + i * Math.PI;
			vector fwd = Vector(Math.Sin(angle), 0, Math.Cos(angle));

			vector mat[4];
			mat[0] = Vector(fwd[2], 0, -fwd[0]);
			mat[1] = vector.Up;
			mat[2] = fwd;
			mat[3] = pos;
			light.SetLocalTransform(mat);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteLights()
	{
		foreach (LightEntity light : m_aLights)
		{
			if (light && !light.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(light);
		}

		m_aLights.Clear();
	}
}

//------------------------------------------------------------------------------------------------
//! Switch at the trailer
class SST_BeaconToggleAction : ScriptedUserAction
{
	protected SST_TrailerBeaconComponent m_Switch;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Switch = SST_TrailerBeaconComponent.Cast(pOwnerEntity.FindComponent(SST_TrailerBeaconComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return m_Switch != null;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(GetOwner().FindComponent(SST_SemiTrailerComponent));
		if (trailer && trailer.IsWrecked())
		{
			SetCannotPerformReason("Trailer is destroyed");
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_Switch && m_Switch.IsOn())
			outName = "Turn beacons off";
		else
			outName = "Turn beacons on";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (m_Switch && Replication.IsServer())
			m_Switch.SetOn(!m_Switch.IsOn());
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}
}
