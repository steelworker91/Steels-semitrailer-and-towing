[ComponentEditorProps(category: "SST/Semitrailer", description: "Damage of a semitrailer: destroyed it keeps its models with burnt materials, its load is destroyed with it")]
class SST_TrailerDamageManagerComponentClass : SCR_DamageManagerComponentClass
{
}

//! Burnt material for the material slots whose name contains m_sMaterialName
[BaseContainerProps(), SCR_BaseContainerCustomTitleField("m_sMaterialName")]
class SST_WreckMaterial
{
	[Attribute(desc: "Part of the material slot name, not case sensitive (SST_Semitrailer matches SST_Semitrailer and SST_SemitrailerPaint)")]
	string m_sMaterialName;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, desc: "Burnt material", params: "emat")]
	ResourceName m_sMaterial;
}

// The hull is set up in the prefab (values of the vanilla truck hull, only explosions count). Destroyed,
// the trailer stays where it is with burnt materials on the same models, like the vanilla wrecks look:
// the trailer, its wheels, hubs and parts (tow hitch, fifth wheel). It is dropped from its tractor, its
// wheels and its load (vehicles on the deck, supplies) are destroyed with it.
// Repaired (game master), it gets its paint and wheels back.
class SST_TrailerDamageManagerComponent : SCR_DamageManagerComponent
{
	[Attribute(desc: "Burnt materials by material slot name, for the trailer and its parts", category: "Wreck")]
	protected ref array<ref SST_WreckMaterial> m_aWreckMaterials;

	[Attribute("", UIWidgets.ResourceNamePicker, "Burnt wheel hubs", params: "emat", category: "Wreck")]
	protected ResourceName m_sHubWreckMaterial;

	[Attribute("{B57AF51778168639}Assets/Vehicles/Wheeled/M923A1/Data/M923A1_Wreck_Wheel.emat", UIWidgets.ResourceNamePicker, "Burnt wheels (vanilla wreck wheel of the same model: M923A1, Ural-4320)", params: "emat", category: "Wreck")]
	protected ResourceName m_sWheelWreckMaterial;

	[Attribute("{8FBC3A6E946F056E}Common/Materials/Default_Transparent.emat", UIWidgets.ResourceNamePicker, "Decals burn off", params: "emat", category: "Wreck")]
	protected ResourceName m_sDecalWreckMaterial;

	[Attribute("0", desc: "Write every hit into the log (server), to check the hull values", category: "Debug")]
	protected bool m_bLogDamage;

	// vanilla puts the prefab model back one frame after a repair (SCR_DestructionBaseHandler.OnRepair)
	protected static const int REPAINT_DELAY = 100;

	//------------------------------------------------------------------------------------------------
	override protected void OnDamageStateChanged(EDamageState newState, EDamageState previousDamageState, bool isJIP)
	{
		super.OnDamageStateChanged(newState, previousDamageState, isJIP);

		bool destroyed = newState == EDamageState.DESTROYED;
		bool repaired = previousDamageState == EDamageState.DESTROYED && !destroyed;
		if (!destroyed && !repaired)
			return;

		// the look is local, every machine (and every joining player) sets it from the damage state
		SetWreck(destroyed);

		// vanilla resets the trailer model with its default materials, the paint of the prefab goes on after that
		if (repaired)
			GetGame().GetCallqueue().CallLater(SetWreck, REPAINT_DELAY, false, false);

		if (isJIP || !Replication.IsServer())
			return;

		if (destroyed)
		{
			DropFromTractor();
			DestroyWheels();
			DestroyLoad();
		}
		else
		{
			RepairWheels();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every hit that comes in, before the multipliers of the hit zone
	override bool HijackDamageHandling(notnull BaseDamageContext damageContext)
	{
		if (m_bLogDamage)
			LogDamage("incoming", damageContext);

		return super.HijackDamageHandling(damageContext);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDamage(notnull BaseDamageContext damageContext)
	{
		super.OnDamage(damageContext);

		if (m_bLogDamage)
			LogDamage("applied", damageContext);
	}

	//------------------------------------------------------------------------------------------------
	protected void LogDamage(string stage, BaseDamageContext damageContext)
	{
		HitZone hull = GetDefaultHitZone();
		if (!hull)
			return;

		string zone = "-";
		if (damageContext.struckHitZone)
			zone = damageContext.struckHitZone.GetName();

		string trailer = "trailer";
		if (GetOwner().GetPrefabData())
			trailer = FilePath.StripPath(GetOwner().GetPrefabData().GetPrefabName());

		float dist = vector.Distance(damageContext.hitPosition, GetOwner().GetOrigin());
		PrintFormat("[SST] %1 %2: %3 %4 on %5 (collider %6, %7 m from the kingpin), hull %8 / %9", trailer, stage, typename.EnumToString(EDamageType, damageContext.damageType), damageContext.damageValue, zone, damageContext.colliderID, dist, hull.GetHealth(), hull.GetMaxHealth());
	}

	//------------------------------------------------------------------------------------------------
	protected SST_SemiTrailerComponent GetTrailer()
	{
		return SST_SemiTrailerComponent.Cast(GetOwner().FindComponent(SST_SemiTrailerComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! A wreck is not towed
	protected void DropFromTractor()
	{
		SST_SemiTrailerComponent trailer = GetTrailer();
		if (!trailer || !trailer.GetTractor())
			return;

		SST_SemiTractorComponent tractor = SST_SemiTractorComponent.Cast(trailer.GetTractor().FindComponent(SST_SemiTractorComponent));
		if (tractor)
			tractor.Uncouple();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla destroys what sits in the slots of a destroyed entity (SCR_DestructionBaseHandler), the
	//! wheels placed as children in the prefab go the same way
	protected void DestroyWheels()
	{
		IEntity child = GetOwner().GetChildren();
		while (child)
		{
			if (child.FindComponent(SST_TrailerWheelComponent))
				DestroyEntity(child);

			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The wheels are no hit zones of the trailer: vanilla wheels hang under the damage manager of their
	//! vehicle (server log: a trailer wheel has no parent hit zone container, not even in a
	//! RegisteringComponentSlotInfo), so the full heal of the game master "Heal" left shot tyres as they
	//! were. It heals them with the trailer now. A trailer tyre never gets destroyed for good while the
	//! trailer lives, see SST_TrailerWheelComponent.SHREDDED_HEALTH.
	override bool CanBeHealed(bool ignoreHealingDOT = true)
	{
		return super.CanBeHealed(ignoreHealingDOT) || HasDamagedWheels();
	}

	//------------------------------------------------------------------------------------------------
	override void FullHeal(bool ignoreHealingDOT = true)
	{
		super.FullHeal(ignoreHealingDOT);

		if (Replication.IsServer())
			RepairWheels();
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasDamagedWheels()
	{
		IEntity child = GetOwner().GetChildren();
		while (child)
		{
			if (child.FindComponent(SST_TrailerWheelComponent))
			{
				SCR_DamageManagerComponent wheelDamage = SCR_DamageManagerComponent.GetDamageManager(child);
				if (wheelDamage && wheelDamage.GetDefaultHitZone() && wheelDamage.GetDefaultHitZone().GetDamageState() != EDamageState.UNDAMAGED)
					return true;
			}

			child = child.GetSibling();
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void RepairWheels()
	{
		IEntity child = GetOwner().GetChildren();
		while (child)
		{
			if (child.FindComponent(SST_TrailerWheelComponent))
			{
				SCR_DamageManagerComponent wheelDamage = SCR_DamageManagerComponent.GetDamageManager(child);
				if (wheelDamage)
					wheelDamage.FullHeal();
			}

			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The load goes with the trailer: the vehicles on the deck, the supplies in the box and in its parts
	protected void DestroyLoad()
	{
		SST_SemiTrailerComponent trailer = GetTrailer();
		if (trailer)
		{
			array<IEntity> loads = {};
			trailer.GetStrapLoads(loads);
			foreach (IEntity load : loads)
			{
				if (load)
					DestroyEntity(load);
			}
		}

		ClearSupplies(GetOwner());

		IEntity child = GetOwner().GetChildren();
		while (child)
		{
			ClearSupplies(child);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearSupplies(IEntity ent)
	{
		SCR_ResourceComponent resources = SCR_ResourceComponent.Cast(ent.FindComponent(SCR_ResourceComponent));
		if (!resources)
			return;

		SCR_ResourceContainer supplies = resources.GetContainer(EResourceType.SUPPLIES);
		if (supplies)
			supplies.SetResourceValue(0);
	}

	//------------------------------------------------------------------------------------------------
	protected void DestroyEntity(IEntity ent)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(ent);
		if (damage && damage.GetDefaultHitZone() && damage.GetState() != EDamageState.DESTROYED)
			damage.Kill(GetInstigator());
	}

	//------------------------------------------------------------------------------------------------
	//! Burnt materials on the models of the trailer, its wheels, hubs and parts. False puts the
	//! materials of the prefab back (MERDC/FIA paint).
	protected void SetWreck(bool wreck)
	{
		IEntity owner = GetOwner();
		if (!owner || owner.IsDeleted())
			return;

		RemapModel(owner, wreck, ResourceName.Empty);

		IEntity child = owner.GetChildren();
		while (child)
		{
			if (child.FindComponent(SST_TrailerWheelComponent))
			{
				RemapModel(child, wreck, m_sWheelWreckMaterial);

				IEntity hub = child.GetChildren();
				while (hub)
				{
					RemapModel(hub, wreck, m_sHubWreckMaterial);
					hub = hub.GetSibling();
				}
			}
			else if (!HasOwnDamage(child))
			{
				// parts like the tow hitch; loads, lights and the like have their own damage
				RemapModel(child, wreck, ResourceName.Empty);
			}

			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasOwnDamage(IEntity ent)
	{
		if (Vehicle.Cast(ent))
			return true;

		return ent.FindComponent(DamageManagerComponent) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! wholeModel: burnt material for every slot of the model, empty: by slot name (WreckMaterialFor).
	//! A model without a burnt material is left alone.
	protected void RemapModel(IEntity ent, bool wreck, ResourceName wholeModel)
	{
		VObject obj = ent.GetVObject();
		if (!obj)
			return;

		map<string, ResourceName> prefabMaterials = new map<string, ResourceName>();
		GetPrefabMaterials(ent, prefabMaterials);

		string remap = string.Empty;
		bool burns = false;
		string materials[256];
		int count = obj.GetMaterials(materials);
		for (int i = 0; i < count; i++)
		{
			string slot = materials[i];

			ResourceName burnt = wholeModel;
			if (burnt.IsEmpty())
				burnt = WreckMaterialFor(slot);

			if (!burnt.IsEmpty())
				burns = true;

			ResourceName target = ResourceName.Empty;
			if (wreck && !burnt.IsEmpty())
				target = burnt;
			else
				prefabMaterials.Find(slot, target);

			if (!target.IsEmpty())
				remap += string.Format("$remap '%1' '%2';", slot, target);
		}

		if (!burns)
			return;

		ent.SetObject(obj, remap);
		ent.Update();
	}

	//------------------------------------------------------------------------------------------------
	//! Materials the prefab puts on the model (MaterialAssignClass of the MeshObject): slot -> material.
	//! SetObject replaces all of them, so they go into every remap.
	protected static void GetPrefabMaterials(IEntity ent, notnull map<string, ResourceName> materials)
	{
		EntityPrefabData prefabData = ent.GetPrefabData();
		if (!prefabData || !prefabData.GetPrefab())
			return;

		IEntitySource source = prefabData.GetPrefab().ToEntitySource();
		BaseContainer mesh = SCR_BaseContainerTools.FindComponentSource(source, "MeshObject");
		if (!mesh)
			return;

		BaseContainerList assigned = mesh.GetObjectArray("Materials");
		if (!assigned)
			return;

		for (int i = 0, n = assigned.Count(); i < n; i++)
		{
			BaseContainer assign = assigned.Get(i);
			string slot = string.Empty;
			ResourceName material = ResourceName.Empty;
			assign.Get("SourceMaterial", slot);
			assign.Get("AssignedMaterial", material);
			if (!slot.IsEmpty() && !material.IsEmpty())
				materials.Set(slot, material);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Burnt material for a material slot, empty if it keeps its material
	protected ResourceName WreckMaterialFor(string material)
	{
		string name = material;
		name.ToLower();

		if (name.Contains("decal"))
			return m_sDecalWreckMaterial;

		if (!m_aWreckMaterials)
			return ResourceName.Empty;

		foreach (SST_WreckMaterial rule : m_aWreckMaterials)
		{
			if (!rule || rule.m_sMaterialName.IsEmpty())
				continue;

			string match = rule.m_sMaterialName;
			match.ToLower();
			if (name.Contains(match))
				return rule.m_sMaterial;
		}

		return ResourceName.Empty;
	}
}
