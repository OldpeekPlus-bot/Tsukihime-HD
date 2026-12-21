package com.yuri.onscripter;

import android.content.Context;
import android.content.res.AssetManager;
import android.os.StatFs;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.List;

final class GameContent {
    interface Progress {
        void update(int percent);
    }

    static final class Location {
        final File game;
        final File saves;

        Location(File game, File saves) {
            this.game = game;
            this.saves = saves;
        }
    }

    private static final String TAG = "Tsukihime";
    private static final String MANIFEST = "game-files.tsv";

    private GameContent() {}

    static synchronized Location prepare(Context context, Progress progress) throws IOException {
        AssetManager assets = context.getAssets();
        MessageDigest manifestDigest = sha256();
        List<Entry> entries = new ArrayList<>();
        long totalBytes = 0;
        try (BufferedReader manifest = new BufferedReader(
                new InputStreamReader(assets.open(MANIFEST), StandardCharsets.UTF_8))) {
            String line;
            while ((line = manifest.readLine()) != null) {
                manifestDigest.update((line + "\n").getBytes(StandardCharsets.UTF_8));
                Entry entry = new Entry(line);
                entries.add(entry);
                totalBytes += entry.size;
            }
        }
        if (entries.isEmpty()) {
            throw new IOException("APK 的游戏资源清单为空。");
        }
        File gameBase = new File(context.getFilesDir(), "game");
        File saves = new File(context.getFilesDir(), "saves");
        makeDirectory(gameBase);
        makeDirectory(saves);

        String version = hex(manifestDigest.digest());
        File active = new File(gameBase, version);
        if (complete(active, entries)) {
            progress.update(100);
            return new Location(active, saves);
        }

        File partial = new File(gameBase, version + ".partial");
        deleteTree(partial);
        long available = new StatFs(gameBase.getAbsolutePath()).getAvailableBytes();
        if (available < totalBytes + (8 * 1024 * 1024L)) {
            long requiredMiB = (totalBytes + (9 * 1024 * 1024L) - 1) / (1024 * 1024L);
            throw new IOException("应用还需要约 " + requiredMiB + " MB 可用空间来准备资源。");
        }

        makeDirectory(partial);
        long copied = 0;
        byte[] buffer = new byte[256 * 1024];
        for (Entry entry : entries) {
            File destination = new File(partial, entry.path);
            makeDirectory(destination.getParentFile());
            MessageDigest digest = sha256();
            long fileBytes = 0;
            try (InputStream input = assets.open("game/" + entry.path, AssetManager.ACCESS_STREAMING);
                 FileOutputStream output = new FileOutputStream(destination)) {
                int length;
                while ((length = input.read(buffer)) != -1) {
                    output.write(buffer, 0, length);
                    digest.update(buffer, 0, length);
                    fileBytes += length;
                    copied += length;
                    progress.update((int) (100 * copied / totalBytes));
                }
                output.getFD().sync();
            }
            if (fileBytes != entry.size || !hex(digest.digest()).equals(entry.sha256)) {
                throw new IOException("APK 内的资源校验失败：" + entry.path);
            }
        }
        File marker = new File(partial, ".ready");
        try (FileOutputStream output = new FileOutputStream(marker)) {
            output.write(1);
            output.getFD().sync();
        }
        deleteTree(active);
        if (!partial.renameTo(active)) {
            throw new IOException("无法启用游戏资源。");
        }
        Log.i(TAG, "Verified " + entries.size() + " bundled files, " + totalBytes + " bytes");
        return new Location(active, saves);
    }

    private static boolean complete(File directory, List<Entry> entries) {
        if (!new File(directory, ".ready").isFile()) return false;
        for (Entry entry : entries) {
            File path = new File(directory, entry.path);
            if (!path.isFile() || path.length() != entry.size) return false;
        }
        return true;
    }

    private static void makeDirectory(File path) throws IOException {
        if (!path.isDirectory() && !path.mkdirs() && !path.isDirectory()) {
            throw new IOException("无法创建应用目录：" + path.getName());
        }
    }

    private static void deleteTree(File path) throws IOException {
        if (!path.exists()) return;
        if (path.isDirectory()) {
            File[] children = path.listFiles();
            if (children == null) throw new IOException("无法读取临时资源目录。");
            for (File child : children) deleteTree(child);
        }
        if (!path.delete()) throw new IOException("无法清理不完整的游戏资源。");
    }

    private static MessageDigest sha256() {
        try {
            return MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new AssertionError(e);
        }
    }

    private static String hex(byte[] bytes) {
        char[] alphabet = "0123456789abcdef".toCharArray();
        char[] text = new char[bytes.length * 2];
        for (int i = 0; i < bytes.length; i++) {
            int value = bytes[i] & 255;
            text[2 * i] = alphabet[value >>> 4];
            text[2 * i + 1] = alphabet[value & 15];
        }
        return new String(text);
    }

    private static final class Entry {
        final long size;
        final String sha256;
        final String path;

        Entry(String row) throws IOException {
            String[] fields = row.split("\t", -1);
            if (fields.length != 3 || !fields[0].matches("[0-9a-f]{64}")
                    || !fields[1].matches("[0-9]+")
                    || !fields[2].matches("(0\\.txt|arc1?\\.nsa|default\\.ttf|fallback\\.otf|bgm/[0-9]{2}\\.wav)")) {
                throw new IOException("APK 的游戏资源清单格式错误。");
            }
            sha256 = fields[0];
            size = Long.parseLong(fields[1]);
            path = fields[2];
        }
    }
}

