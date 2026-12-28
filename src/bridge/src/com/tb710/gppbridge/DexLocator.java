package com.tb710.gppbridge;

import java.io.BufferedReader;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.nio.charset.StandardCharsets;
import java.util.Enumeration;
import java.util.HashMap;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * Pure-Java zero-dependency DEX feature locator with version-fingerprinted disk cache.
 * Immune to Honor GameAssistant R8 obfuscation renames across any future updates.
 */
public class DexLocator {
    private static final String CACHE_FILE = "tb710_hook_cache.conf";

    public String gueCls = "";
    public String gueOpenSr = "";
    public String gueCloseSr = "";
    public String dsIsHdr = "";
    public String dsSetHdr = "";

    public boolean isComplete() {
        return !gueCls.isEmpty() && !gueOpenSr.isEmpty() && !gueCloseSr.isEmpty()
                && !dsIsHdr.isEmpty() && !dsSetHdr.isEmpty();
    }

    @Override
    public String toString() {
        return "DexLocator{gueCls=" + gueCls
                + ", openSr=" + gueOpenSr
                + ", closeSr=" + gueCloseSr
                + ", dsIsHdr=" + dsIsHdr
                + ", dsSetHdr=" + dsSetHdr + "}";
    }

    public static DexLocator resolve(String apkPath, File cacheDir) {
        DexLocator loc = new DexLocator();
        if (apkPath == null || apkPath.isEmpty()) return loc;
        File apkFile = new File(apkPath);
        if (!apkFile.exists()) return loc;

        String sig = apkFile.length() + "_" + apkFile.lastModified() + "_v1";
        File cacheFile = (cacheDir != null) ? new File(cacheDir, CACHE_FILE) : null;

        if (cacheFile != null && cacheFile.exists()) {
            Map<String, String> m = readMap(cacheFile);
            if (sig.equals(m.get("apk_sig"))) {
                loc.gueCls = nz(m.get("gue_cls"));
                loc.gueOpenSr = nz(m.get("gue_open_sr"));
                loc.gueCloseSr = nz(m.get("gue_close_sr"));
                loc.dsIsHdr = nz(m.get("ds_is_hdr"));
                loc.dsSetHdr = nz(m.get("ds_set_hdr"));
                if (loc.isComplete()) {
                    return loc;
                }
            }
        }

        // Cache miss or GameAssistant updated -> scan classes*.dex inside APK
        ZipFile zf = null;
        try {
            zf = new ZipFile(apkFile);
            Enumeration<? extends ZipEntry> en = zf.entries();
            while (en.hasMoreElements()) {
                ZipEntry ze = en.nextElement();
                String name = ze.getName();
                if (!name.startsWith("classes") || !name.endsWith(".dex") || name.contains("/")) {
                    continue;
                }
                byte[] dex = readEntry(zf, ze);
                if (dex != null && dex.length > 112) {
                    scanDex(dex, loc);
                    if (loc.isComplete()) break;
                }
            }
        } catch (Throwable ignored) {
        } finally {
            if (zf != null) {
                try { zf.close(); } catch (Throwable ignored) {}
            }
        }

        if (cacheFile != null && loc.isComplete()) {
            Map<String, String> out = new HashMap<>();
            out.put("apk_sig", sig);
            out.put("gue_cls", loc.gueCls);
            out.put("gue_open_sr", loc.gueOpenSr);
            out.put("gue_close_sr", loc.gueCloseSr);
            out.put("ds_is_hdr", loc.dsIsHdr);
            out.put("ds_set_hdr", loc.dsSetHdr);
            writeMap(cacheFile, out);
        }
        return loc;
    }

    private static String nz(String s) {
        return s == null ? "" : s;
    }

    private static byte[] readEntry(ZipFile zf, ZipEntry ze) throws Exception {
        InputStream is = zf.getInputStream(ze);
        try {
            ByteArrayOutputStream bos = new ByteArrayOutputStream((int) Math.max(4096, ze.getSize()));
            byte[] buf = new byte[16384];
            int n;
            while ((n = is.read(buf)) > 0) {
                bos.write(buf, 0, n);
            }
            return bos.toByteArray();
        } finally {
            is.close();
        }
    }

    private static int u32(byte[] b, int off) {
        return (b[off] & 0xFF)
                | ((b[off + 1] & 0xFF) << 8)
                | ((b[off + 2] & 0xFF) << 16)
                | ((b[off + 3] & 0xFF) << 24);
    }

    private static int u16(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off + 1] & 0xFF) << 8);
    }

    private static int readUleb128(byte[] b, int[] pos) {
        int result = 0;
        int shift = 0;
        int p = pos[0];
        while (true) {
            int cur = b[p++] & 0xFF;
            result |= (cur & 0x7F) << shift;
            if ((cur & 0x80) == 0) break;
            shift += 7;
        }
        pos[0] = p;
        return result;
    }

    private static String readDexString(byte[] b, int stringIdsOff, int idx) {
        int dataOff = u32(b, stringIdsOff + idx * 4);
        int[] p = new int[] { dataOff };
        readUleb128(b, p); // utf16_size
        int start = p[0];
        int end = start;
        while (end < b.length && b[end] != 0) end++;
        return new String(b, start, end - start, StandardCharsets.UTF_8);
    }

    private static int findStringIdx(byte[] b, int strCount, int strOff, String exact, String prefix) {
        // Binary search works on exact; linear scan over string_ids is <3ms for 60k strings when matching first byte
        byte targetFirst = (exact != null ? exact : prefix).getBytes(StandardCharsets.UTF_8)[0];
        for (int i = 0; i < strCount; i++) {
            int dataOff = u32(b, strOff + i * 4);
            int p = dataOff;
            while ((b[p++] & 0x80) != 0) {}
            if (p >= b.length || b[p] != targetFirst) continue;
            int end = p;
            while (end < b.length && b[end] != 0) end++;
            String s = new String(b, p, end - p, StandardCharsets.UTF_8);
            if (exact != null ? s.equals(exact) : s.startsWith(prefix)) {
                return i;
            }
        }
        return -1;
    }

    private static void scanDex(byte[] b, DexLocator loc) {
        if (b[0] != 'd' || b[1] != 'e' || b[2] != 'x' || b[3] != '\n') return;
        int strCount = u32(b, 56);
        int strOff = u32(b, 60);
        int typeCount = u32(b, 64);
        int typeOff = u32(b, 68);
        int protoOff = u32(b, 76);
        int methodOff = u32(b, 92);
        int classCount = u32(b, 96);
        int classOff = u32(b, 100);

        int idxOpenSr = findStringIdx(b, strCount, strOff, "openGraphicsEnhance", null);
        int idxCloseSr = findStringIdx(b, strCount, strOff, "closeGraphicsEnhance", null);
        int idxCloseFrc = findStringIdx(b, strCount, strOff, null, "closeFrameRate isSupportV2");
        int idxIsHdr = findStringIdx(b, strCount, strOff, null, "isSupportHdr pkgName=");
        int idxSetHdr = findStringIdx(b, strCount, strOff, null, "updateContentHdr pkgName=");

        if (idxOpenSr < 0 && idxCloseSr < 0 && idxCloseFrc < 0 && idxIsHdr < 0 && idxSetHdr < 0) {
            return;
        }

        // Pre-resolve type indices for DisplayService
        int dsTypeIdx = -1;
        for (int i = 0; i < typeCount; i++) {
            int descStrIdx = u32(b, typeOff + i * 4);
            String desc = readDexString(b, strOff, descStrIdx);
            if ("Lcom/hihonor/gameassistant/server/service/DisplayService;".equals(desc)) {
                dsTypeIdx = i;
                break;
            }
        }

        for (int ci = 0; ci < classCount; ci++) {
            int cOff = classOff + ci * 32;
            int classTypeIdx = u32(b, cOff);
            int classDataOff = u32(b, cOff + 24);
            if (classDataOff == 0) continue;

            // Quick filter: only inspect DisplayService, GUEServiceUtil, or short obfuscated root classes
            String desc = readDexString(b, strOff, u32(b, typeOff + classTypeIdx * 4));
            boolean isDisplayService = (classTypeIdx == dsTypeIdx);
            boolean isGueCandidate = !isDisplayService && (
                    desc.endsWith("/GUEServiceUtil;")
                    || (desc.startsWith("L") && desc.endsWith(";") && desc.indexOf('/') < 0 && desc.length() <= 8)
            );
            if (!isDisplayService && !isGueCandidate) continue;

            int[] pos = new int[] { classDataOff };
            int staticFieldsSize = readUleb128(b, pos);
            int instanceFieldsSize = readUleb128(b, pos);
            int directMethodsSize = readUleb128(b, pos);
            int virtualMethodsSize = readUleb128(b, pos);

            // Skip fields
            for (int i = 0; i < staticFieldsSize + instanceFieldsSize; i++) {
                readUleb128(b, pos);
                readUleb128(b, pos);
            }

            int totalMethods = directMethodsSize + virtualMethodsSize;
            int methodIdx = 0;
            for (int mi = 0; mi < totalMethods; mi++) {
                if (mi == directMethodsSize) methodIdx = 0;
                methodIdx += readUleb128(b, pos);
                readUleb128(b, pos); // access_flags
                int codeOff = readUleb128(b, pos);
                if (codeOff == 0) continue;

                int mOff = methodOff + methodIdx * 8;
                int protoIdx = u16(b, mOff + 2);
                int nameStrIdx = u32(b, mOff + 4);

                if (isDisplayService) {
                    if (loc.dsIsHdr.isEmpty() && idxIsHdr >= 0 && codeContainsConstString(b, codeOff, idxIsHdr)) {
                        if (protoShortyEquals(b, protoOff, strOff, protoIdx, "ZL")) {
                            loc.dsIsHdr = readDexString(b, strOff, nameStrIdx);
                        }
                    }
                    if (loc.dsSetHdr.isEmpty() && idxSetHdr >= 0 && codeContainsConstString(b, codeOff, idxSetHdr)) {
                        if (protoShortyEquals(b, protoOff, strOff, protoIdx, "VLLZ")) {
                            loc.dsSetHdr = readDexString(b, strOff, nameStrIdx);
                        }
                    }
                } else {
                    if (idxCloseFrc >= 0 && loc.gueCls.isEmpty() && codeContainsConstString(b, codeOff, idxCloseFrc)) {
                        loc.gueCls = descriptorToClassName(desc);
                    }
                    if (idxOpenSr >= 0 && loc.gueOpenSr.isEmpty()
                            && protoShortyEquals(b, protoOff, strOff, protoIdx, "ZL")
                            && codeContainsConstString(b, codeOff, idxOpenSr)) {
                        loc.gueCls = descriptorToClassName(desc);
                        loc.gueOpenSr = readDexString(b, strOff, nameStrIdx);
                    }
                    if (idxCloseSr >= 0 && loc.gueCloseSr.isEmpty()
                            && protoShortyEquals(b, protoOff, strOff, protoIdx, "ZL")
                            && codeContainsConstString(b, codeOff, idxCloseSr)) {
                        loc.gueCls = descriptorToClassName(desc);
                        loc.gueCloseSr = readDexString(b, strOff, nameStrIdx);
                    }
                }
            }
            if (loc.isComplete()) break;
        }
    }

    private static boolean protoShortyEquals(byte[] b, int protoOff, int strOff, int protoIdx, String expected) {
        int shortyStrIdx = u32(b, protoOff + protoIdx * 12);
        return expected.equals(readDexString(b, strOff, shortyStrIdx));
    }

    private static String descriptorToClassName(String desc) {
        if (desc.startsWith("L") && desc.endsWith(";")) {
            return desc.substring(1, desc.length() - 1).replace('/', '.');
        }
        return desc;
    }

    /**
     * Scans Dalvik code_item 16-bit units for const-string (0x1a) or const-string/jumbo (0x1b)
     * referencing targetStrIdx.
     */
    private static boolean codeContainsConstString(byte[] b, int codeOff, int targetStrIdx) {
        int insnsSize = u32(b, codeOff + 12);
        int base = codeOff + 16;
        for (int i = 0; i < insnsSize; i++) {
            int u = u16(b, base + i * 2);
            int op = u & 0xFF;
            if (op == 0x1a && i + 1 < insnsSize) {
                int sIdx = u16(b, base + (i + 1) * 2);
                if (sIdx == targetStrIdx) return true;
            } else if (op == 0x1b && i + 2 < insnsSize) {
                int sIdx = u16(b, base + (i + 1) * 2) | (u16(b, base + (i + 2) * 2) << 16);
                if (sIdx == targetStrIdx) return true;
            }
        }
        return false;
    }

    private static Map<String, String> readMap(File f) {
        Map<String, String> m = new HashMap<>();
        try {
            BufferedReader br = new BufferedReader(
                    new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8));
            String line;
            while ((line = br.readLine()) != null) {
                int eq = line.indexOf('=');
                if (eq > 0) {
                    m.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
                }
            }
            br.close();
        } catch (Throwable ignored) {
        }
        return m;
    }

    private static void writeMap(File f, Map<String, String> m) {
        try {
            File dir = f.getParentFile();
            if (dir != null && !dir.exists()) dir.mkdirs();
            File tmp = new File(f.getAbsolutePath() + ".tmp");
            OutputStreamWriter w = new OutputStreamWriter(new FileOutputStream(tmp), StandardCharsets.UTF_8);
            for (Map.Entry<String, String> e : m.entrySet()) {
                w.write(e.getKey() + "=" + e.getValue() + "\n");
            }
            w.flush();
            w.close();
            tmp.renameTo(f);
        } catch (Throwable ignored) {
        }
    }

    // Standalone CLI self-test entry point (runnable on PC against real APKs!)
    public static void main(String[] args) {
        for (String p : args) {
            long t0 = System.currentTimeMillis();
            DexLocator loc = resolve(p, null);
            long dt = System.currentTimeMillis() - t0;
            System.out.println(p + " (" + dt + "ms) -> " + loc + " complete=" + loc.isComplete());
        }
    }
}
