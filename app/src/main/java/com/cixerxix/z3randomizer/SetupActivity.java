package com.cixerxix.z3randomizer;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.security.MessageDigest;

// First-run screen. The game needs zelda3_assets.dat, which is built from the
// player's own US ROM (no game data ships with the app). If it doesn't exist
// yet, ask for the ROM, check it, and hand it to the game, which builds the
// assets file on startup (see BuildAssetsFromRom in main.c).
public class SetupActivity extends Activity {
    private static final int kPickRom = 1;
    private static final String kUsSha1 = "6d4f10a8b10e10dbe624cb23cf03b88bb8252973";
    private TextView status;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        File dir = getExternalFilesDir(null);
        if (dir != null && hasAssetsOrRom(dir)) {
            startGame();
            return;
        }
        showSetupScreen();
    }

    private static boolean hasAssetsOrRom(File dir) {
        if (new File(dir, "zelda3_assets.dat").exists())
            return true;
        String[] names = dir.list();
        if (names != null) {
            for (String n : names) {
                String l = n.toLowerCase();
                if (l.endsWith(".sfc") || l.endsWith(".smc"))
                    return true;
            }
        }
        return false;
    }

    private void startGame() {
        startActivity(new Intent(this, MainActivity.class));
        finish();
    }

    private void showSetupScreen() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setBackgroundColor(Color.BLACK);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        root.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("A Link to the Past - Randomizer");
        title.setTextColor(0xffe0a800);
        title.setTextSize(22);
        title.setGravity(Gravity.CENTER);
        root.addView(title);

        TextView info = new TextView(this);
        info.setText("\nThis app does not include any game data.\n\n" +
                "Select your own copy of the US ROM:\n" +
                "Legend of Zelda, The - A Link to the Past (USA).sfc\n\n" +
                "The game files are built from it once and stored with the app.\n");
        info.setTextColor(Color.WHITE);
        info.setTextSize(16);
        info.setGravity(Gravity.CENTER);
        root.addView(info);

        Button pick = new Button(this);
        pick.setText("Choose ROM file");
        pick.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) { pickRom(); }
        });
        root.addView(pick);

        Button quit = new Button(this);
        quit.setText("Quit");
        quit.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) { finish(); }
        });
        root.addView(quit);

        status = new TextView(this);
        status.setTextColor(0xffff7060);
        status.setTextSize(16);
        status.setGravity(Gravity.CENTER);
        root.addView(status);

        setContentView(root);
        pick.requestFocus();  // usable with a controller
    }

    private void pickRom() {
        Intent intent;
        if (Build.VERSION.SDK_INT >= 19)
            intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        else
            intent = new Intent(Intent.ACTION_GET_CONTENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, kPickRom);
        } catch (Exception e) {
            status.setText("No file picker available. Copy the ROM (.sfc) into\n" +
                    "Android/data/com.cixerxix.z3randomizer/files instead.");
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != kPickRom || resultCode != RESULT_OK || data == null || data.getData() == null)
            return;
        String err = importRom(data.getData());
        if (err != null)
            status.setText(err);
        else
            startGame();
    }

    private String importRom(Uri uri) {
        byte[] rom;
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[65536];
            int n;
            while ((n = in.read(buf)) > 0) {
                bos.write(buf, 0, n);
                if (bos.size() > 8 * 1024 * 1024)
                    return "That file is too big to be the ROM.";
            }
            rom = bos.toByteArray();
        } catch (Exception e) {
            return "Could not read the file: " + e.getMessage();
        }
        int skip = (rom.length & 0x7fff) == 512 ? 512 : 0;  // copier header
        if (rom.length - skip != 0x100000)
            return "That is not the US A Link to the Past ROM (wrong size).";
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-1");
            md.update(rom, skip, rom.length - skip);
            StringBuilder sb = new StringBuilder();
            for (byte b : md.digest())
                sb.append(String.format("%02x", b & 0xff));
            if (!sb.toString().equals(kUsSha1))
                return "That ROM is not supported (SHA-1 " + sb + ").\n" +
                        "The USA version is required.";
        } catch (Exception e) {
            return "SHA-1 unavailable: " + e.getMessage();
        }
        File dir = getExternalFilesDir(null);
        if (dir == null)
            return "App storage is not available.";
        dir.mkdirs();
        try (FileOutputStream out = new FileOutputStream(new File(dir, "rom_import.sfc"))) {
            out.write(rom);
        } catch (Exception e) {
            return "Could not save the ROM: " + e.getMessage();
        }
        return null;
    }
}
