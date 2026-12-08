using System;
using HarmonyLib;
using Il2CppInterop.Runtime.Injection;
using Inutan;
using Protocol;
using UnityEngine;
using YooAsset;

namespace RozefieldPlugin
{
    /// <summary>
    /// Handles the dedicated Tools bar button ID 2009 ("Parasol Etiquette", UIExpressionIcon 2009)
    /// without ANY Bug Net origin (no Weapon_InsectNet_01, no NewWeaponType=7 mutation, no Bug Net spells).
    ///
    /// Strictly follows the character's equipped Umbrella skin ID (CharacterModel.UmbrellaItemID,
    /// falling back to the owned 107xxxx Parasol weapon's umbrella ID -> UmbrellaConfigure.AssetFullName)
    /// and attaches the Umbrella prefab directly to the main character's right-hand bone.
    /// </summary>
    [HarmonyPatch]
    internal static class ParasolEtiquettePatch
    {
        private const int PARASOL_TOOL_EXPR_ID = 2009;
        private const int PARASOL_WEAPON_MIN = 1070000;
        private const int PARASOL_WEAPON_MAX = 1079999;
        private const int DEFAULT_UMBRELLA_ID = 4000;

        private static readonly Vector3 HAND_POS = new Vector3(0.066f, 0.047f, 0.000f);
        private static readonly Quaternion HAND_ROT = Quaternion.Euler(72.2f, 96.9f, 83.8f);
        private static readonly Vector3 HAND_SCALE = new Vector3(0.75f, 0.75f, 0.75f);

        private static bool _holdingParasol;
        private static int _activeUmbrellaId;
        private static GameObject _parasolPivot;
        private static GameObject _spawnedUmbrella;
        private static AssetHandle _umbrellaHandle;

        internal static void Init()
        {
            ClassInjector.RegisterTypeInIl2Cpp<ParasolTickHost>();
            var go = new GameObject("RozefieldParasolHost");
            UnityEngine.Object.DontDestroyOnLoad(go);
            go.hideFlags = HideFlags.HideAndDontSave;
            go.AddComponent<ParasolTickHost>();
        }

        private static void CleanupUmbrellaMesh()
        {
            if (_parasolPivot != null)
            {
                try { UnityEngine.Object.Destroy(_parasolPivot); } catch { }
                _parasolPivot = null;
                _spawnedUmbrella = null;
            }
            else if (_spawnedUmbrella != null)
            {
                try { UnityEngine.Object.Destroy(_spawnedUmbrella); } catch { }
                _spawnedUmbrella = null;
            }
            if (_umbrellaHandle != null)
            {
                try { _umbrellaHandle.Release(); } catch { }
                _umbrellaHandle = null;
            }
        }

        private static void UnequipParasol()
        {
            CleanupUmbrellaMesh();
            _activeUmbrellaId = 0;
            _holdingParasol = false;
        }

        private static int ResolveActiveUmbrellaSkinId()
        {
            // 1. Primary source: active character's equipped Umbrella skin ID
            try
            {
                var ent = IPlayerSystem.MainCharacterEntity;
                if (ent != null)
                {
                    var cm = ent.CharacterModel;
                    if (cm != null && cm.UmbrellaItemID > 0)
                        return cm.UmbrellaItemID;
                }
            }
            catch { }

            // 2. Secondary source: owned 107xxxx Parasol weapon in bag -> skin ID = weaponId - 1070000
            try
            {
                var list = IBagsSystem.GetWeaponList(false);
                if (list != null)
                {
                    for (int i = list.Count - 1; i >= 0; i--)
                    {
                        var item = list[i];
                        if (item == null) continue;
                        int id = item.ID;
                        if (id > PARASOL_WEAPON_MIN && id <= PARASOL_WEAPON_MAX)
                            return id - PARASOL_WEAPON_MIN;
                    }
                }
            }
            catch { }

            return DEFAULT_UMBRELLA_ID;
        }

        private static Transform FindRightHandBone(Transform root)
        {
            if (root == null) return null;
            var all = root.GetComponentsInChildren<Transform>(true);
            if (all == null) return root;
            string[] candidates = { "Bip001 R Hand", "R_Hand", "RightHand", "Hand_R", "Weapon_R", "RightHandAttach" };
            for (int c = 0; c < candidates.Length; c++)
            {
                for (int i = 0; i < all.Length; i++)
                {
                    var t = all[i];
                    if (t != null && t.name.Equals(candidates[c], StringComparison.OrdinalIgnoreCase))
                        return t;
                }
            }
            for (int i = 0; i < all.Length; i++)
            {
                var t = all[i];
                if (t != null && t.name.IndexOf("R Hand", StringComparison.OrdinalIgnoreCase) >= 0)
                    return t;
            }
            return root;
        }

        private static bool TryAttachUmbrellaDirectly(int umbrellaId)
        {
            if (umbrellaId <= 0) return false;
            try
            {
                var ucfg = UmbrellaConfigureManager.FindUmbrella(umbrellaId, false);
                string assetPath = ucfg?.AssetFullName;
                if (string.IsNullOrEmpty(assetPath))
                {
                    Plugin.Log.LogWarning($"[ParasolEtiquette] Umbrella skin ID {umbrellaId} not found in umbrella.bytes.");
                    return false;
                }

                var ent = IPlayerSystem.MainCharacterEntity;
                Transform charRoot = ent?.gameObject?.transform;
                if (charRoot == null) return false;

                Transform attachBone = FindRightHandBone(charRoot);
                if (attachBone == null) return false;

                CleanupUmbrellaMesh();

                string yooPath = assetPath.StartsWith("Assets/", StringComparison.OrdinalIgnoreCase)
                    ? assetPath
                    : $"Assets/ResBundle/{assetPath}.prefab";
                var handle = YooAssets.LoadAssetSync(yooPath);
                if (handle == null || handle.AssetObject == null)
                {
                    Plugin.Log.LogWarning($"[ParasolEtiquette] YooAssets.LoadAssetSync failed for '{yooPath}'.");
                    return false;
                }

                var prefab = handle.AssetObject.TryCast<GameObject>();
                if (prefab == null)
                {
                    handle.Release();
                    return false;
                }

                _umbrellaHandle = handle;

                _parasolPivot = new GameObject("RozefieldParasolPivot");
                _parasolPivot.transform.SetParent(attachBone, false);
                _parasolPivot.transform.localPosition = HAND_POS;
                _parasolPivot.transform.localRotation = HAND_ROT;
                _parasolPivot.transform.localScale = HAND_SCALE;

                _spawnedUmbrella = UnityEngine.Object.Instantiate(prefab, _parasolPivot.transform);
                _spawnedUmbrella.transform.localPosition = Vector3.zero;
                _spawnedUmbrella.transform.localRotation = Quaternion.identity;
                _spawnedUmbrella.transform.localScale = Vector3.one;
                _spawnedUmbrella.SetActive(true);

                _activeUmbrellaId = umbrellaId;
                Plugin.Log.LogInfo($"[ParasolEtiquette] Equipped Umbrella skin ID {umbrellaId} ('{yooPath}') directly on '{attachBone.name}' (zero Bug Net origin).");
                return true;
            }
            catch (Exception e)
            {
                Plugin.Log.LogError($"[ParasolEtiquette] TryAttachUmbrellaDirectly error: {e.Message}");
                return false;
            }
        }

        internal static void Tick()
        {
            if (!_holdingParasol) return;
            // Re-sync if character changed umbrella skin or reloaded model
            int curSkin = ResolveActiveUmbrellaSkinId();
            if (_spawnedUmbrella == null || curSkin != _activeUmbrellaId)
                TryAttachUmbrellaDirectly(curSkin);
        }

        internal static void LateTick() { }

        [HarmonyPrefix]
        [HarmonyPatch(typeof(UIEmotionSystem), nameof(UIEmotionSystem.OnClickTools))]
        private static bool OnClickToolsPrefix(int id)
        {
            if (id != PARASOL_TOOL_EXPR_ID)
            {
                if (_holdingParasol)
                    UnequipParasol();
                return true;
            }

            try
            {
                if (_holdingParasol)
                {
                    UnequipParasol();
                    Plugin.Log.LogInfo("[ParasolEtiquette] Unequipped parasol.");
                    return false;
                }

                // Unequip any active gather weapon cleanly first, then attach the player's umbrella skin directly
                try { IPlayerSystem.MainCharacterChangeGatherWeapon(false, null, null); } catch { }

                int skinId = ResolveActiveUmbrellaSkinId();
                _holdingParasol = TryAttachUmbrellaDirectly(skinId);
            }
            catch (Exception e)
            {
                Plugin.Log.LogError($"[ParasolEtiquette] OnClickTools(2009) error: {e.Message}");
                UnequipParasol();
            }

            return false;
        }

        [HarmonyPostfix]
        [HarmonyPatch(typeof(PlayerSystem), nameof(PlayerSystem.MainPlayerChangeGatherWeapon))]
        private static void OnGatherWeaponChanged(bool isEquip, EquipItemModel model)
        {
            if (_holdingParasol && isEquip && model != null)
                UnequipParasol();
        }
    }

    internal class ParasolTickHost : MonoBehaviour
    {
        public ParasolTickHost(IntPtr ptr) : base(ptr) { }

        private void Update()
        {
            ParasolEtiquettePatch.Tick();
        }

        private void LateUpdate()
        {
            ParasolEtiquettePatch.LateTick();
        }
    }
}
