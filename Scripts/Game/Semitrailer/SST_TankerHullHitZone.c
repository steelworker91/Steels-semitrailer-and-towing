// Hull of the fuel semitrailer: the vanilla flammable hull, with its smoke and fire along the whole
// tank. Vanilla puts them at one point (m_vParticleOffset), on an 11 m tank that's only the middle.
class SST_TankerHullHitZone : SCR_FlammableHitZone
{
	[Attribute(desc: "More points for the smoke and fire, owner space (m_vParticleOffset stays the first one)", category: "Effects")]
	protected ref array<vector> m_aExtraParticleOffsets;

	protected ref array<ParticleEffectEntity> m_aExtraParticles = {};
	protected ResourceName m_sExtraParticle;

	//------------------------------------------------------------------------------------------------
	override protected void UpdateFireEffects(SCR_EBurningState fireState)
	{
		super.UpdateFireEffects(fireState);

		if (System.IsConsoleApp() || !m_aExtraParticleOffsets)
			return;

		// the same particle the vanilla hit zone shows at its own point
		ResourceName particle;
		if (fireState == SCR_EBurningState.SMOKING_LIGHT)
			particle = m_sDamagedParticle;
		else if (fireState == SCR_EBurningState.SMOKING_HEAVY || fireState == SCR_EBurningState.SMOKING_IGNITING)
			particle = m_sDamagedParticleHeavy;
		else if (fireState == SCR_EBurningState.BURNING)
			particle = m_sBurningParticle;

		if (particle == m_sExtraParticle)
			return;

		StopExtraParticles();
		m_sExtraParticle = particle;

		IEntity owner = GetOwner();
		if (particle.IsEmpty() || !owner)
			return;

		ParticleEffectEntitySpawnParams spawnParams = new ParticleEffectEntitySpawnParams();
		spawnParams.FollowParent = owner;
		spawnParams.PlayOnSpawn = true;
		spawnParams.UseFrameEvent = true;
		spawnParams.DeleteWhenStopped = true;

		foreach (vector offset : m_aExtraParticleOffsets)
		{
			spawnParams.Transform[3] = offset;
			ParticleEffectEntity effect = ParticleEffectEntity.SpawnParticleEffect(particle, spawnParams);
			if (effect)
				m_aExtraParticles.Insert(effect);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StopExtraParticles()
	{
		foreach (ParticleEffectEntity effect : m_aExtraParticles)
		{
			if (effect)
				SCR_ParticleHelper.StopParticleEmissionAndLights(effect);
		}

		m_aExtraParticles.Clear();
		m_sExtraParticle = ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	void ~SST_TankerHullHitZone()
	{
		StopExtraParticles();
	}
}
