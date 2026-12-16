# Laporan Perbaikan CineFlow

## Perubahan
- UI baru dengan satu gaya kotak, lebar mengikuti terminal, warna secukupnya (`ui.c`).
- Player dipisah ke `player.c`: tiga animasi (luar angkasa, laut, panggung), progress real-time, tanpa kedip.
- Model video ditambah tahun, deskripsi, posisi tontonan, waktu terakhir diputar.
- Format data versi 2, tetap membaca versi 1 dengan backup otomatis.

## Menu dan fitur
- Menu: Browse, Search, My Watchlist, Watch History, Continue Watching, Settings, Exit.
- Film dipilih dari daftar dengan angka; tidak perlu mengetik ID.
- Halaman detail: Play/Continue, watchlist, rating, Play from Start.
- Pencarian judul dan genre digabung. CRUD film ada di Settings; watchlist dikelola di My Watchlist.
- Autosave setiap perubahan.

## Bug yang diperbaiki
1. `video.c` tidak menyertakan `<limits.h>`: gagal compile di Linux.
2. Player mencetak "Average rating" dua kali, border rusak, progress dan status menimpa baris lain.
3. Stop membuang posisi tontonan; posisi tidak pernah disimpan.
4. Keluar player dengan M/Q menyisakan sesi aktif yang memblokir pemutaran lain.
5. Tombol panah (diawali Esc) menghentikan playback di Linux.
6. Riwayat menampilkan waktu sebagai angka epoch.
7. Karakter kontrol pada judul bisa membuat file data tidak bisa dimuat.
8. Data hanya disimpan saat Exit, hilang bila program dihentikan paksa.
9. Tidak ada penanganan Ctrl+C (terminal bisa tertinggal dalam mode tanpa echo).
10. Folder `data/` yang belum ada membuat penyimpanan gagal.

Executable lama dan file sementara `cineflow.db.tmp.*` tidak disertakan.

## Hasil pengujian
- Linux, GCC 13.3, `-std=c11 -Wall -Wextra -Wpedantic -Werror`: lolos.
- Uji otomatis di pseudo-terminal: 15 alur wajib, CRUD film, buat/rename watchlist, film tamat,
  terminal 44x16 dan diperbesar saat memutar, Ctrl+C. Semua lolos.
- AddressSanitizer + UBSan + leak detection: tidak ada temuan pada alur yang diuji.
- Data versi 1 termuat dan dibackup; file rusak tidak ditimpa.
- Windows: compile dengan MinGW-w64 lolos, **belum dijalankan** di Windows.

## Keterbatasan
- Perilaku di konsol Windows (tombol, warna, penyimpanan) perlu dicoba langsung.
- Like/Dislike tidak dibuat; rating 1-5 sudah mewakili.
- Maksimal 9 watchlist.
- Karakter lebar (emoji, CJK) pada judul bisa menggeser border; terminal di bawah 40 kolom akan wrap.
- Di layar menu, ubah ukuran terminal baru terlihat setelah menekan tombol.
- Animasi hanya simulasi, bukan video.
