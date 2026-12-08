// Game Master property "Supplies" for the 2-PN-4. Its editable entity is the front unit, the supplies are on the
// platform the front unit spawned and tows (SST_FrontAxleComponent). Vanilla only looks at the entity itself and
// its children, the platform is neither, so the front unit had no properties at all.
// Runs where the attribute manager reads and writes the values: on the server.

// The attribute line has to be repeated, otherwise the class stops being a config class (see SST_EditorTrait.c)
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
modded class SCR_SupplyContainerValueAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_ResourceContainer GetContainer(notnull IEntity entity, out SCR_ResourceComponent component)
	{
		SCR_ResourceContainer container = super.GetContainer(entity, component);
		if (container)
			return container;

		SST_FrontAxleComponent frontAxle = SST_FrontAxleComponent.Cast(entity.FindComponent(SST_FrontAxleComponent));
		if (!frontAxle)
			return null;

		IEntity platform = frontAxle.GetTrailer();
		if (!platform)
			return null;

		return super.GetContainer(platform, component);
	}
}
