// Landing leg of a small drawbar trailer that swings up while the trailer is coupled and comes down
// again when it is uncoupled. The leg is a child entity of the trailer with its own model, its origin on
// the hinge, and it turns about its own X axis. Only a look: the parked trailer stands on m_vLegFoot of
// SST_SemiTrailerComponent, the coupled one hangs on the tow hook.

[ComponentEditorProps(category: "SST/Semitrailer", description: "Landing leg that folds up while the trailer is coupled")]
class SST_TrailerLegComponentClass : ScriptComponentClass
{
}

class SST_TrailerLegComponent : ScriptComponent
{
	[Attribute("90", UIWidgets.EditBox, "Angle of the folded leg about the hinge (X axis of the leg) [deg], positive swings the foot backwards")]
	protected float m_fFoldedAngle;

	[Attribute("1", UIWidgets.EditBox, "Time to fold the leg up [s]")]
	protected float m_fFoldTime;

	[Attribute("0.4", UIWidgets.EditBox, "Time to let the leg down [s], short: the uncoupled trailer is put on it right away")]
	protected float m_fUnfoldTime;

	protected SST_SemiTrailerComponent m_Trailer;
	protected vector m_aBase[4];
	protected bool m_bBaseSet;
	protected float m_fFold = -1;	// 0 down, 1 folded up, -1 not shown yet: starts in the current state

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_Trailer)
		{
			IEntity parent = owner.GetParent();
			if (parent)
				m_Trailer = SST_SemiTrailerComponent.Cast(parent.FindComponent(SST_SemiTrailerComponent));

			if (!m_Trailer)
				return;
		}

		if (!m_bBaseSet)
		{
			owner.GetLocalTransform(m_aBase);
			m_bBaseSet = true;
		}

		// the tractor is known on every machine (SST_SemiTractorComponent sets it on clients as well)
		float target = 0;
		if (m_Trailer.GetTractor())
			target = 1;

		if (m_fFold < 0)
		{
			m_fFold = target;
		}
		else
		{
			if (m_fFold == target)
				return;

			if (target > m_fFold)
				m_fFold = Math.Min(m_fFold + timeSlice / Math.Max(m_fFoldTime, 0.01), target);
			else
				m_fFold = Math.Max(m_fFold - timeSlice / Math.Max(m_fUnfoldTime, 0.01), target);
		}

		// ease in and out
		float t = m_fFold * m_fFold * (3 - 2 * m_fFold);
		float a = t * m_fFoldedAngle * Math.DEG2RAD;
		float c = Math.Cos(a);
		float s = Math.Sin(a);

		vector mat[4];
		mat[0] = m_aBase[0];
		mat[1] = m_aBase[1] * c + m_aBase[2] * s;
		mat[2] = m_aBase[2] * c - m_aBase[1] * s;
		mat[3] = m_aBase[3];
		owner.SetLocalTransform(mat);
	}
}
