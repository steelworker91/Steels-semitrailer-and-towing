[ComponentEditorProps(category: "SST/Semitrailer", description: "Damage of the fuel semitrailer, the full tank goes up in a chain of fuel explosions")]
class SST_TankerDamageManagerComponentClass : SST_TrailerDamageManagerComponentClass
{
}

// The main blast comes from the vanilla fuel secondary explosion (the SST table has a tier above a full
// vanilla fuel truck). On top of that the tank bursts at the front and at the rear, one after the other,
// as long as there was enough fuel in it. The wreck (burnt materials, dropped from the tractor) is the
// one of every semitrailer (SST_TrailerDamageManagerComponent).
class SST_TankerDamageManagerComponent : SST_TrailerDamageManagerComponent
{
	[Attribute("{72BEEF40AF179763}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Large.et", UIWidgets.ResourceNamePicker, "Explosion where the tank bursts", params: "et", category: "Tank burst")]
	protected ResourceName m_sBurstPrefab;

	[Attribute("0 1.4 -1.5", UIWidgets.Coords, "First burst, trailer space (front of the tank)", category: "Tank burst")]
	protected vector m_vBurstFront;

	[Attribute("0 1.4 -9", UIWidgets.Coords, "Second burst, trailer space (rear of the tank)", category: "Tank burst")]
	protected vector m_vBurstRear;

	[Attribute("300", UIWidgets.EditBox, "Delay between the bursts [ms]", category: "Tank burst")]
	protected int m_iBurstDelay;

	[Attribute("4551", UIWidgets.EditBox, "Fuel needed for the bursts [l] (more than a full vanilla fuel truck)", category: "Tank burst")]
	protected float m_fBurstMinFuel;

	[Attribute("", UIWidgets.ResourceNamePicker, "Burnt tank", params: "emat", category: "Wreck")]
	protected ResourceName m_sTankWreckMaterial;

	[Attribute("", UIWidgets.ResourceNamePicker, "Burnt trailer frame", params: "emat", category: "Wreck")]
	protected ResourceName m_sTrailerWreckMaterial;

	//------------------------------------------------------------------------------------------------
	override protected void OnDamageStateChanged(EDamageState newState, EDamageState previousDamageState, bool isJIP)
	{
		super.OnDamageStateChanged(newState, previousDamageState, isJIP);

		if (isJIP || newState != EDamageState.DESTROYED || m_sBurstPrefab.IsEmpty())
			return;

		if (GetDefaultHitZone() && GetDefaultHitZone().IsProxy())
			return;

		float fuel;
		GetSecondaryExplosionPosition(SCR_FuelHitZone, fuel);
		if (fuel < m_fBurstMinFuel)
			return;

		GetGame().GetCallqueue().CallLater(Burst, m_iBurstDelay, false, m_vBurstFront);
		GetGame().GetCallqueue().CallLater(Burst, m_iBurstDelay * 2, false, m_vBurstRear);
	}

	//------------------------------------------------------------------------------------------------
	protected void Burst(vector localPos)
	{
		IEntity owner = GetOwner();
		if (!owner || owner.IsDeleted())
			return;

		Instigator instigator = GetInstigator();
		if (!instigator)
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.Transform[3] = localPos;
		SecondaryExplosion(m_sBurstPrefab, instigator, params);
	}

	//------------------------------------------------------------------------------------------------
	//! Material names of the tanker model: SST_Tank*, SST_Semitrailer* and the decal sheet
	override protected ResourceName WreckMaterialFor(string material)
	{
		string name = material;
		name.ToLower();

		if (name.Contains("decal"))
			return super.WreckMaterialFor(material);

		if (name.Contains("tank"))
			return m_sTankWreckMaterial;

		if (name.Contains("semitrailer"))
			return m_sTrailerWreckMaterial;

		return super.WreckMaterialFor(material);
	}
}
