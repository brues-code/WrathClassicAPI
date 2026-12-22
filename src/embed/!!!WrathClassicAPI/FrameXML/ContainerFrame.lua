-- The bag-frame globals 3.80's ContainerFrame_Shared.lua and ItemUtil.lua use
-- that 3.3.5's ContainerFrame.lua does not define. NUM_TOTAL_BAG_FRAMES counts
-- the equipped bags (there is no reagent bag), and
-- ContainerFrame_GetContainerNumSlots answers C_Container.GetContainerNumSlots,
-- since this backpack is never extended.

NUM_TOTAL_BAG_FRAMES = NUM_BAG_FRAMES;

function ContainerFrame_GetContainerNumSlots(id)
	return C_Container.GetContainerNumSlots(id);
end
