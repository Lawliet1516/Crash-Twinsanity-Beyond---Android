package org.twinsanity.beyond;

import android.app.Activity;
import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * A imagem do disco escolhida no seletor de arquivos do Android: usada onde está quando dá para saber o caminho; senão copiada
 * para a pasta do app. De um .zip a imagem é extraída para lá.
 */
final class DiscImport {
    interface Progress {
        void at(long done, long total);
    }

    static String name(Activity activity, Uri uri) {
        try (Cursor cursor = activity.getContentResolver().query(uri, null, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int column = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (column >= 0 && cursor.getString(column) != null) {
                    return cursor.getString(column);
                }
            }
        }
        return "disco.iso";
    }

    static boolean image(String name) {
        String lower = name.toLowerCase();
        return lower.endsWith(".iso") || lower.endsWith(".bin") || lower.endsWith(".img");
    }

    /** O caminho do arquivo escolhido, se o app pode lê-lo ali mesmo; null se não. */
    static String path(Activity activity, Uri uri) {
        String path = null;
        if (DocumentsContract.isDocumentUri(activity, uri)) {
            String id = DocumentsContract.getDocumentId(uri);
            int colon = id.indexOf(':');
            if ("com.android.externalstorage.documents".equals(uri.getAuthority()) && colon > 0) {
                String volume = id.substring(0, colon);
                path = (volume.equals("primary") ? Environment.getExternalStorageDirectory().getPath() : "/storage/" + volume)
                        + "/" + id.substring(colon + 1);
            } else if (id.startsWith("raw:")) {
                path = id.substring(4);
            }
        }
        if (path == null) {
            // Os da pasta Download pelo nome
            path = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), name(activity, uri)).getPath();
        }
        return new File(path).canRead() ? path : null;
    }

    /** Copia (ou extrai do .zip) para a pasta do app; devolve o caminho. */
    static String copy(Activity activity, Uri uri, Progress progress) throws IOException {
        ContentResolver resolver = activity.getContentResolver();
        String name = name(activity, uri);
        File folder = activity.getExternalFilesDir("discos");
        try (InputStream in = resolver.openInputStream(uri)) {
            if (in == null) {
                throw new IOException("não consegui abrir o arquivo");
            }
            if (!name.toLowerCase().endsWith(".zip")) {
                long total = -1;
                try (android.os.ParcelFileDescriptor file = resolver.openFileDescriptor(uri, "r")) {
                    total = file == null ? -1 : file.getStatSize();
                }
                return write(in, new File(folder, name), total, progress);
            }
            ZipInputStream zip = new ZipInputStream(in);
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null;) {
                // Só o nome: um caminho do .zip nunca sai da pasta do app
                String inside = new File(entry.getName()).getName();
                if (!entry.isDirectory() && image(inside)) {
                    return write(zip, new File(folder, inside), entry.getSize(), progress);
                }
            }
        }
        throw new IOException("não há .iso dentro deste .zip");
    }

    private static String write(InputStream in, File target, long total, Progress progress) throws IOException {
        if (total > target.getParentFile().getUsableSpace()) {
            throw new IOException("falta espaço: são precisos " + (total >> 20) + " MB livres");
        }
        File partial = new File(target.getPath() + ".parte");
        try {
            try (OutputStream out = new FileOutputStream(partial)) {
                byte[] buffer = new byte[1 << 20];
                long done = 0, told = 0;
                for (int n; (n = in.read(buffer)) > 0;) {
                    out.write(buffer, 0, n);
                    done += n;
                    if (done - told > 16 << 20) {
                        told = done;
                        progress.at(done, total);
                    }
                }
            }
            if (!partial.renameTo(target)) {
                throw new IOException("não consegui gravar o arquivo");
            }
        } finally {
            partial.delete();
        }
        return target.getPath();
    }
}
