"""Where the artwork sits on the 360 px round screen. Shared by pack.py and home.py."""
# Home portrait: a square crop of tia-master.png around the whole figure (alpha bbox
# 165,14 - 1086,1241), scaled so she fills the screen height.
PORTRAIT_CROP = (12, 14, 1239, 1241)
PORTRAIT_SIZE = 348
PORTRAIT_Y = 6                      # screen y of the portrait's top edge
# Close-up (side key): fills the round display, eyes and wordmark inside its safe area.
OUTFIT_CROP = (136, 158, 1116, 1138)
OUTFIT_SIZE = 360
# Both eyes with their lids, in master pixels (tia-expression.png has them closed).
EYES = (396, 373, 869, 548)


def to_view(crop, size, x, y):
    """Master pixel -> view pixel."""
    k = size / (crop[2] - crop[0])
    return (x - crop[0]) * k, (y - crop[1]) * k
