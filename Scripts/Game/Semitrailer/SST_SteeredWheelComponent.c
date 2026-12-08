// Steered wheel of a full trailer (see SST_FrontAxleComponent). It is a child of the front unit, so SST
// still runs its suspension and rolling, but it is held where the axle of the platform is: its position
// turns with the platform about the kingpin, its heading stays with the front unit, so the wheel steers by
// the drawbar angle (stub axle steering, not a turntable).

[ComponentEditorProps(category: "SST/Semitrailer", description: "Trailer wheel steered by the drawbar, kept under the platform")]
class SST_SteeredWheelComponentClass : SST_TrailerWheelComponentClass
{
}

class SST_SteeredWheelComponent : SST_TrailerWheelComponent
{
	protected SST_SemiTractorComponent m_FrontUnit;
	protected vector m_aRest[4];
	protected bool m_bRestSet;

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		IEntity front = owner.GetParent();
		if (!front)
			return;

		if (!m_bRestSet)
		{
			m_FrontUnit = SST_SemiTractorComponent.Cast(front.FindComponent(SST_SemiTractorComponent));
			owner.GetLocalTransform(m_aRest);
			m_bRestSet = true;
		}

		IEntity body;
		if (m_FrontUnit)
			body = m_FrontUnit.GetTrailer();

		vector pos = m_aRest[3];
		if (body)
		{
			// angle of the platform against the front unit, + = platform turned to the right
			vector fwd = front.VectorToLocal(body.GetTransformAxis(2));
			float angle = Math.Atan2(fwd[0], fwd[2]);
			vector pivot = m_FrontUnit.GetFifthWheelPos();
			vector arm = pos - pivot;
			float c = Math.Cos(angle);
			float s = Math.Sin(angle);
			pos = pivot + Vector(arm[0] * c + arm[2] * s, arm[1], arm[2] * c - arm[0] * s);
		}

		m_aBase[0] = m_aRest[0];
		m_aBase[1] = m_aRest[1];
		m_aBase[2] = m_aRest[2];
		m_aBase[3] = pos;
		m_bBaseSet = true;

		super.EOnFrame(owner, timeSlice);
	}
}
