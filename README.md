# CineFlow - Simulasi Netflix

CineFlow adalah program simulasi layanan streaming video berbasis terminal, ditulis dengan bahasa C (C11) tanpa library eksternal. Pengguna dapat menambah film atau seri, menyusun watchlist, memutar video (simulasi animasi ASCII), melihat riwayat, mencari video, dan memberi rating.

## Fitur dan kesesuaian dengan tugas

| Spesifikasi tugas | Di aplikasi |
|---|---|
| Struktur data video (judul, kategori, durasi, rating) | `Video` di `include/video.h` |
| Struktur data daftar tontonan (nama, koleksi video) | `Watchlist` di `include/watchlist.h` |
| Menambah video | Settings > Tambah film |
| Membuat watchlist dan menambah video | My Watchlist > `A`, buka daftar > `A` |
| Menampilkan semua video beserta kategori dan rating | Browse Movies |
| Memutar video dari watchlist | My Watchlist > pilih daftar > pilih film > Play |
| Menghentikan pemutaran | `S` atau `Esc` di player |
| Edit dan hapus watchlist | Buka daftar > `E` / `H` |
| Bonus: riwayat | Watch History |
| Bonus: cari judul atau kategori | Search Movies |
| Bonus: rating video yang sudah ditonton | Detail film > Rate Movie |

## Alur program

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

Setiap perubahan langsung disimpan. Dari layar mana pun, tekan `0` untuk kembali.

## Build dan jalankan

Butuh GCC. Jalankan dari folder proyek.

Linux:

```sh
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.c -o cineflow
./cineflow
```

Windows (PowerShell, GCC dari MSYS2 UCRT64):

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src\*.c -o cineflow.exe
.\cineflow.exe
```

Gunakan Windows Terminal, PowerShell, atau CMD. MinTTY (Git Bash) tidak mendukung player.

## Cara penggunaan

Menu cukup ditekan angkanya, tanpa Enter. Isian teks diakhiri Enter; isian kosong berarti batal.

1. **Lihat katalog:** tekan `1`, lalu angka film untuk membuka detailnya.
2. **Tambah film:** `6` Settings > `1`, isi judul, genre, jenis, durasi, tahun, dan deskripsi.
3. **Buat watchlist:** `3` > `A`, ketik nama. Buka daftarnya, tekan `A` untuk menambah film.
4. **Putar film:** buka detail film > `1`.
5. **Lanjutkan tontonan:** `5` Continue Watching.
6. **Beri rating:** setelah menonton, buka detail > `3`, pilih 1-5.
7. **Cari:** `2`, ketik sebagian judul atau genre.
8. **Keluar:** `0` di menu utama.

| Tombol | Fungsi |
|---|---|
| `1`-`9` | Pilih menu atau film |
| `0` / `Esc` / `B` | Kembali |
| `N` / `P` | Halaman berikut / sebelumnya |
| `P` / `R` / `Space` | Pause / resume di player |
| `S` / `Esc` | Stop, kembali ke detail |
| `M` | Kembali ke menu utama dari player |
| `F` | Kecepatan simulasi 1x / 10x / 60x (untuk demo) |

Settings juga berisi edit/hapus film dan pilihan warna.

## Data

Disimpan otomatis ke `data/cineflow.db` setiap ada perubahan (format `CINEFLOW|2`). Data lama `CINEFLOW|1` tetap bisa dibaca; salinannya dibuat di `data/cineflow.db.v1.bak`. Versi program lama tidak bisa membaca format 2. File rusak tidak ditimpa.

Film demo (termasuk tahun dan deskripsinya) bersifat fiktif.

## Struktur

```text
include/   header tiap modul
src/main.c               inisialisasi dan data demo
src/cli.c                layar menu, daftar, detail, settings
src/ui.c                 kotak, warna, input
src/player.c             player animasi ASCII
src/app.c, video.c, watchlist.c, history.c, playback.c, search.c   logika
src/storage*.c           simpan/muat
src/terminal_platform.c  lapisan Windows/Linux
data/                    file data
```

## Struktur folder

```text
include/                 header tiap modul
src/main.c               inisialisasi dan data demo
src/cli.c                layar menu, daftar, detail, settings
src/ui.c                 kotak, warna, input
src/player.c             player animasi ASCII
src/app.c, video.c, watchlist.c, history.c, playback.c, search.c   logika
src/storage*.c           simpan dan muat data
src/terminal_platform.c  lapisan Windows/Linux
data/                    file data
```

## Anggota kelompok

- Rafif Arvazean
- [Nama anggota 2]
- [Nama anggota 3]
