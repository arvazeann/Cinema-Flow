# CineFlow - Simulasi Netflix (Bahasa C)

CineFlow adalah program simulasi layanan streaming video yang dijalankan di terminal. Pengguna bisa melihat katalog film dan series, menyusun watchlist, memutar video (simulasi), menghentikan dan melanjutkan tontonan, melihat riwayat, mencari video, dan memberi rating. Kode dibagi per modul: file `.c` di folder `src/` dan header di folder `include/`.

Proyek ini dibuat untuk **Tugas Projek kelompok berbasis bahasa C**.

## Anggota kelompok

| Nama | NIM |
|---|---|
| Daffa Hibatullah Javier | 21114022610013 |
| Fadhilah Ramadhani Wulanudin | 21114022610015 |
| Jeason Febriano Irawan Pamo | 21114022610023 |
| Rafif Arvazean | 21114022610041 |
| Zaena Nur Azizah | 21114022610049 |

## Daftar isi

1. [Tentang proyek](#1-tentang-proyek)
2. [Fitur](#2-fitur)
3. [Cara compile dan menjalankan](#3-cara-compile-dan-menjalankan)
4. [Data awal](#4-data-awal)
5. [Panduan penggunaan](#5-panduan-penggunaan)
6. [Struktur data](#6-struktur-data)
7. [Penyimpanan data](#7-penyimpanan-data)
8. [Penjelasan kode per bagian](#8-penjelasan-kode-per-bagian)
9. [Keputusan desain](#9-keputusan-desain)
10. [Batas dan validasi input](#10-batas-dan-validasi-input)
11. [Pengujian](#11-pengujian)

## 1. Tentang proyek

### Latar belakang

Tugas ini meminta program C yang mensimulasikan fitur dasar layanan streaming: menambah video, membuat watchlist, menampilkan video, memutar dan menghentikan video, serta mengedit dan menghapus watchlist. Riwayat, pencarian, dan rating adalah fitur bonus.

### Gambaran singkat

- Tidak ada video sungguhan. Pemutaran ditampilkan sebagai animasi ASCII dengan waktu dan progress bar.
- Tanpa GUI, internet, atau database. Data ada di memori, lalu disimpan ke file teks.
- Dipakai oleh satu pengguna lokal, tanpa login.

### Sistem yang digunakan

| Item | Keterangan |
|---|---|
| Bahasa | C11 |
| Library standar | `stdio`, `stdlib`, `string`, `ctype`, `time`, `limits`, `math`, `errno`, `signal`, `stdarg`, `stddef` |
| Khusus Windows | `windows.h`, `conio.h`, `io.h`, `direct.h`, `process.h`, `fcntl.h`, `sys/stat.h` |
| Khusus Linux | `termios.h`, `unistd.h`, `sys/select.h`, `sys/ioctl.h`, `sys/stat.h`, `fcntl.h` |
| Tampilan | kotak ASCII dan warna ANSI |

## 2. Fitur

### Fitur wajib

| No | Spesifikasi | Di aplikasi |
|---|---|---|
| 1 | Menambah video baru | Settings > Tambah film |
| 2 | Membuat watchlist dan menambah video | My Watchlist > `A`, buka daftar > `A` |
| 3 | Menampilkan semua video, kategori, dan rating | Browse Movies |
| 4 | Memilih video dari watchlist lalu memutarnya | My Watchlist > daftar > film > `1` |
| 5 | Menghentikan pemutaran | `S` atau `Esc` di player |
| 6 | Edit dan hapus watchlist | Buka daftar > `E` atau `H` |

### Fitur bonus

| Fitur | Di aplikasi |
|---|---|
| Riwayat tontonan (waktu terakhir dan jumlah diputar) | Watch History |
| Cari berdasarkan judul atau kategori | Search Movies |
| Rating untuk video yang sudah ditonton (1-5) | Detail film > Rate Movie |

### Fitur tambahan

- Player animasi dengan pause, resume, dan kecepatan 1x, 10x, 60x.
- Continue Watching: posisi tontonan disimpan dan bisa dilanjutkan.
- Edit dan hapus film; watchlist dan riwayat ikut diperbarui.
- Simpan otomatis setiap ada perubahan.
- Tampilan mengikuti lebar terminal.
- Satu kode untuk Windows dan Linux.

## 3. Cara compile dan menjalankan

Pastikan `gcc` sudah terpasang (di Windows bisa lewat MSYS2 atau MinGW).

**Windows (PowerShell)**

```powershell
gcc -Iinclude src\*.c -o cineflow.exe
.\cineflow.exe
```

**Linux**

```sh
gcc -Iinclude src/*.c -o cineflow
./cineflow
```

Catatan:

- Jalankan perintah di folder root proyek (yang berisi `src` dan `include`).
- Folder `data` dibuat otomatis di tempat program dijalankan.
- Pakai Windows Terminal, PowerShell, atau CMD. MinTTY (Git Bash) tidak mendukung player.
- Untuk memeriksa warning: tambahkan `-std=c11 -Wall -Wextra -Wpedantic -Werror`.

## 4. Data awal

Saat pertama dijalankan, program membuat watchlist kosong `My List` dan lima judul fiktif:

| Judul | Kategori | Jenis | Durasi (menit) | Tahun |
|---|---|---|---|---|
| The Last Signal | Science Fiction | Film | 118 | 2024 |
| Paper Moons | Drama | Film | 104 | 2022 |
| Kitchen Stories | Comedy | Series | 32 | 2023 |
| Wild Earth | Nature | Series | 48 | 2025 |
| The Quiet Harbor | Mystery | Film | 126 | 2021 |

Rating awal kosong sampai pengguna memberi rating. Untuk mengembalikan data awal, tutup program lalu hapus `data/cineflow.db`.

## 5. Panduan penggunaan

### Alur program

```mermaid
flowchart TD
    A[Jalankan program] --> B{Ada data tersimpan?}
    B -- Tidak --> C[Buat katalog demo]
    B -- Ya --> D[Muat data]
    C --> M[Menu utama]
    D --> M
    M --> E[Browse / Search]
    M --> W[My Watchlist]
    M --> H[History / Continue Watching]
    M --> S[Settings]
    W --> L[Pilih watchlist]
    E --> F[Detail film]
    L --> F
    H --> F
    F --> P[Player]
    P -- Stop / tamat --> F
    P -- Menu --> M
    F --> R[Rating / atur watchlist]
    M --> X[Exit]
```

Setiap perubahan langsung disimpan. Di layar menu, tekan `0` untuk kembali.

Menu ditekan angkanya tanpa Enter. Isian teks diakhiri Enter; isian kosong berarti batal.

### Menu utama

```text
1  Browse Movies
2  Search Movies
3  My Watchlist
4  Watch History
5  Continue Watching
6  Settings
0  Exit
```

### Penjelasan tiap menu

**Browse Movies.** Menampilkan semua video dengan judul, tahun, kategori, durasi, rating, dan status tontonan. Tekan angka untuk membuka detail, `N`/`P` untuk pindah halaman. Di terminal sempit, rating dipindah ke halaman detail jika tidak muat.

**Search Movies.** Ketik sebagian judul atau kategori. Huruf besar dan kecil dianggap sama. Contoh: `harbor` atau `drama`. Tekan `S` di halaman hasil untuk mencari lagi.

**My Watchlist.** Menampilkan semua daftar beserta jumlah filmnya. `A` membuat daftar baru. Di dalam daftar:

| Tombol | Fungsi |
|---|---|
| `1`-`9` | Buka detail film |
| `A` | Tambah film ke daftar |
| `E` | Ganti nama daftar |
| `H` | Hapus daftar (dengan konfirmasi) |

**Watch History.** Film yang pernah diputar, terbaru di atas. `C` menghapus riwayat beserta posisi tontonan; rating tetap ada.

**Continue Watching.** Film yang belum selesai, dengan persentase yang sudah ditonton.

**Settings.** Tambah film, edit atau hapus film, dan warna ON/OFF. Saat mengedit, tekan Enter untuk mempertahankan nilai lama.

### Halaman detail film

| Tombol | Fungsi |
|---|---|
| `1` | Play atau Continue Watching |
| `2` | Tambah atau hapus dari watchlist (jika daftar lebih dari satu, pilih daftarnya) |
| `3` | Beri rating 1-5 (hanya film yang sudah ditonton) |
| `4` | Putar dari awal (muncul jika ada posisi tersimpan) |
| `0` | Kembali |

### Kontrol player

| Tombol | Fungsi |
|---|---|
| `P` / `R` | Pause / resume |
| `Space` | Pause atau resume |
| `S` / `Esc` / `0` | Stop dan kembali ke detail |
| `M` | Kembali ke menu utama |
| `F` | Kecepatan 1x, 10x, 60x (untuk demo) |

## 6. Struktur data

### `Video`

| Field | Tipe | Keterangan |
|---|---|---|
| `id` | int | ID unik |
| `title` | char[101] | Judul |
| `category` | char[51] | Kategori |
| `type` | VideoType | Film atau Series |
| `duration_minutes` | int | Durasi |
| `rating_total`, `rating_count` | double, unsigned | Untuk menghitung rata-rata |
| `user_rating` | int | Rating pengguna (0 = belum) |
| `year` | int | Tahun rilis (0 = belum diisi) |
| `description` | char[241] | Deskripsi |
| `resume_seconds` | int | Posisi tontonan (0 = belum, -1 = selesai) |
| `last_played` | long long | Waktu terakhir diputar |

### `Watchlist`

| Field | Tipe | Keterangan |
|---|---|---|
| `id` | int | ID daftar |
| `name` | char[101] | Nama daftar |
| `video_ids` | int* | Array dinamis berisi ID video |
| `count`, `capacity` | size_t | Jumlah isi dan kapasitas |

Watchlist menyimpan ID, bukan salinan video, sehingga perubahan di katalog otomatis terlihat di semua daftar.

### Struct pendukung

| Struct | Fungsi |
|---|---|
| `VideoCatalog` | Array dinamis seluruh video |
| `WatchlistCollection` | Array dinamis seluruh watchlist |
| `HistoryEntry`, `WatchHistory` | Catatan tontonan |
| `Playback` | Video yang sedang diputar, status, dan progres |
| `User` | Nama, watchlist, dan riwayat |
| `AppState` | Seluruh data program |

## 7. Penyimpanan data

Data disimpan di `data/cineflow.db` setiap ada perubahan. Kolom dipisah dengan `|`; karakter `|` di dalam teks diberi escape sehingga tetap aman.

| Awalan | Isi |
|---|---|
| `CINEFLOW` | Versi format |
| `USER` | ID dan nama pengguna |
| `META` | ID berikutnya untuk video dan watchlist |
| `VIDEO` | id, jenis, durasi, total rating, jumlah rating, rating pengguna, judul, kategori |
| `PROGRESS` | id video, posisi (detik), waktu terakhir diputar |
| `INFO` | id video, tahun, deskripsi |
| `WATCHLIST` | id dan nama daftar |
| `ITEM` | id daftar dan id video |
| `HISTORY` | id video dan waktu ditonton |

Contoh isi file:

```text
CINEFLOW|2
USER|1|Local User
META|6|3
VIDEO|2|0|104|0x0p+0|0|0|Paper Moons|Drama
PROGRESS|2|0|0
INFO|2|2022|Dua saudara menelusuri surat-surat lama ibu mereka...
WATCHLIST|2|Akhir Pekan
ITEM|2|2
```

Penyimpanan ditulis ke file sementara lebih dulu, lalu menggantikan file lama. File yang rusak tidak ditimpa. Data format versi 1 tetap bisa dibaca dan dibackup ke `data/cineflow.db.v1.bak`.

## 8. Penjelasan kode per bagian

Kode dibagi ke beberapa file di `src/`. Nama file tiap bagian tertulis di judulnya.

### Bagian 1: Struktur data dan deklarasi (`include/*.h`)
Semua `struct`, `enum`, dan prototipe fungsi. `Status` dipakai sebagai kode hasil operasi.

### Bagian 2: Katalog video (`video.c`)

| Fungsi | Penjelasan |
|---|---|
| `catalog_add()` | Menambah video (fitur wajib) |
| `catalog_find_by_id()` | Mencari video berdasarkan ID |
| `catalog_update()`, `catalog_remove()` | Mengubah dan menghapus video |
| `video_set_user_rating()` | Menyimpan rating |
| `video_average_rating()` | Menghitung rata-rata |

### Bagian 3: Watchlist (`watchlist.c`)

| Fungsi | Penjelasan |
|---|---|
| `watchlist_create()` | Membuat daftar (fitur wajib) |
| `watchlist_add_video()` | Menambah video tanpa duplikat |
| `watchlist_remove_video()` | Mengeluarkan video |
| `watchlist_rename()`, `watchlist_delete()` | Edit dan hapus daftar |

### Bagian 4: Riwayat, pemutaran, pencarian (`history.c`, `playback.c`, `search.c`)

| Fungsi | Penjelasan |
|---|---|
| `history_add()` | Mencatat tontonan |
| `history_contains()` | Memeriksa apakah video pernah ditonton |
| `playback_start()`, `playback_stop()` | Memulai dan menghentikan pemutaran |
| `search_matches()` | Mencocokkan judul atau kategori |

### Bagian 5: Logika aplikasi (`app.c`)

| Fungsi | Penjelasan |
|---|---|
| `app_play()` | Mencatat riwayat lalu mulai dari posisi tersimpan |
| `app_finish_playback()` | Menyimpan posisi atau menandai selesai |
| `app_remove_video()` | Menghapus video dari katalog, watchlist, dan riwayat |
| `app_rate_watched_video()` | Rating hanya untuk video yang sudah ditonton |

### Bagian 6: Penyimpanan (`storage.c`, `storage_platform.c`)

| Fungsi | Penjelasan |
|---|---|
| `storage_load()` | Membaca dan memvalidasi file |
| `storage_save()` | Menyimpan lewat file sementara |
| `write_escaped()`, `unescape_field()` | Mengamankan karakter pemisah |

### Bagian 7: Terminal (`terminal_platform.c`)
Memakai `#ifdef _WIN32` agar satu kode berjalan di dua sistem.

| Fungsi | Penjelasan |
|---|---|
| `terminal_key()` | Membaca tombol tanpa menunggu Enter |
| `terminal_size()` | Membaca ukuran terminal |
| `terminal_monotonic_seconds()` | Waktu untuk progress pemutaran |

### Bagian 8: Tampilan (`ui.c`)

| Fungsi | Penjelasan |
|---|---|
| `ui_begin()`, `ui_end()` | Header dan footer layar |
| `ui_row()`, `ui_split()`, `ui_wrap()` | Isi kotak |
| `ui_key()`, `ui_prompt()`, `ui_confirm()` | Input pengguna |

### Bagian 9: Player animasi (`player.c`)

| Fungsi | Penjelasan |
|---|---|
| `draw_art()` | Menggambar animasi sesuai kategori |
| `draw()` | Menampilkan judul, waktu, progress bar, dan status |
| `player_run()` | Loop pemutaran (fitur wajib) |

**Cara kerja `player_run()`**

1. `app_play()` mencatat riwayat dan mengambil posisi terakhir.
2. Setiap sekitar 0,1 detik, waktu yang berlalu ditambahkan ke progres (kecuali saat pause).
3. Tombol dibaca tanpa Enter, lalu layar digambar ulang di posisi yang sama agar tidak berkedip.
4. Saat stop, posisi disimpan. Saat tamat, film ditandai selesai.

### Bagian 10: Menu dan layar (`cli.c`)

| Fungsi | Penjelasan |
|---|---|
| `cli_run()` | Menu utama |
| `list_screen()` | Daftar film untuk semua menu |
| `detail_screen()` | Halaman detail |
| `watchlist_screen()` | Kelola watchlist |
| `search_screen()`, `settings_screen()` | Pencarian dan pengaturan |

### Bagian 11: Program utama (`main.c`)
`main()` memuat data (atau membuat data contoh), menjalankan menu, lalu menyimpan sebelum keluar.

## 9. Keputusan desain

| Topik | Keputusan | Alasan |
|---|---|---|
| Memori | Array dinamis | Jumlah video dan riwayat tidak dibatasi ukuran tetap |
| Isi watchlist | Menyimpan ID video | Data selalu sinkron dengan katalog |
| Penyimpanan | File teks berversi | Mudah diperiksa dan tetap membaca data lama |
| Navigasi | Tombol angka, `0` untuk kembali | Tidak perlu menghafal banyak perintah |
| Pemutaran | Animasi berbasis waktu nyata | Terasa seperti player; `F` mempercepat demo |
| Struktur kode | Dipecah per modul di `src/` dan `include/` | Tiap file punya satu tanggung jawab, lebih mudah dicari dan dikerjakan berkelompok |

## 10. Batas dan validasi input

| Item | Batas |
|---|---|
| Judul | 100 byte |
| Kategori | 50 byte |
| Deskripsi | 240 byte |
| Nama watchlist | 100 byte |
| Jumlah watchlist | 9 |
| Durasi | 1-100000 menit |
| Tahun | 1888-2100 |
| Rating | 1-5 |

- Input angka di form film diulang sampai valid. Rating yang tidak valid menampilkan pesan lalu kembali ke detail.
- Tombol yang tidak dikenal tidak menghentikan program. Di sebagian besar menu muncul pesan; di player tombol diabaikan, dan di layar pilih watchlist kembali ke detail.
- Karakter kontrol pada teks diganti spasi.
- Hapus film, watchlist, atau riwayat meminta konfirmasi.
- `Ctrl+C` mengembalikan terminal ke kondisi normal.
- Emoji atau huruf CJK pada judul bisa menggeser garis kotak.

## 11. Pengujian

Di Linux, program dikompilasi dengan `-std=c11 -Wall -Wextra -Wpedantic -Werror` tanpa warning. Skenario berikut diuji di terminal simulasi, dengan AddressSanitizer dan UBSan tanpa temuan:

- Menjalankan pertama kali, katalog, dan detail film.
- Tambah dan hapus dari watchlist; buat, ganti nama, dan hapus daftar.
- Putar, pause, resume, stop, lanjutkan, dan tamat.
- Riwayat, pencarian dengan dan tanpa hasil, serta rating.
- Tambah, edit, dan hapus film.
- Input tidak valid, `Ctrl+C`, terminal kecil, dan data tetap ada setelah dibuka lagi.

Versi Windows sudah lolos kompilasi dengan MinGW, tetapi belum diuji dijalankan.
