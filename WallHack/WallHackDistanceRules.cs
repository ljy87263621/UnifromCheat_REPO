namespace UnifromCheat_REPO.WallHack
{
    public static class WallHackDistanceRules
    {
        public static bool ShouldShow(float sqrDistance, float maxDistance)
        {
            if (maxDistance <= 0f)
                return true;

            return sqrDistance <= maxDistance * maxDistance;
        }
    }
}
