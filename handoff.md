# handoff.md: libstb (از اینجا شروع کن)

تاریخ: 2026-12-04. بخش «۰و» (پایین) جدیدترین وضعیت است و خودکفا؛ زیرش جزئیات هر دور (جدیدترین اول) و تاریخچه‌ی قدیمی‌تر است. **کاربر کار را متوقف کرد: کد دیگری نوشته نشده، فقط همین فایل به‌روز شد.**

## ۰و. آخرین کار: threshold و warp generic، رفع CI (2026-12-04، کار متوقف شد)

**وضعیت دقیق:** `warp` هم تمام شد و روی origin است (commit `348142a`). `colorspace` فقط **خوانده شد** (`colorspace.hpp`) و هیچ خطی از آن عوض نشده. working tree بجز همین فایل تمیز است. origin تا `348142a` رفته و شامل morphology، threshold، warp و رفع‌های CI هست.

**چیزهایی که این دور انجام شد (به ترتیب):**
1. **CI coverage (lcov):** `coverage lcov` رکورد `FN:` تابعی که با docstring شروع می‌شود روی خط docstring می‌گذارد؛ آن خط statement نیست و `DA:` ندارد. `genhtml` از lcov 2.3.x با `unexpected category UNK` رد می‌کند (بازتولید شد: 2.3.2 خطا می‌دهد، 2.0 و 2.4 و 2.6 نه؛ نسخه‌ی lcov در CI را لاگ چاپ نمی‌کند و از رفتار حدس زده شد). **تصمیم کاربر:** اسکریپت اصلاح lcov و `--ignore-errors` نه ("در ctoon از این بازی‌ها نمی‌زدیم")؛ ابزار ارتقا یابد. در `.github/workflows/cmake.yml` اول `apt-get install lcov` (وابستگی‌های perl مثل `Capture::Tiny`، بدون آن lcov 2.6 اجرا نمی‌شود)، بعد `git clone --depth 1 --branch v2.6` و `make LCOV_NO_DOC=1 LCOV_NO_XS=1 install`. روی origin و کار می‌کند.
2. `tests/python/test_reduce.py`: `np = pytest.importorskip("numpy")` مثل بقیه. `pyproject.toml`: `uharfbuzz` در extra تست روی Windows ARM64 حذف شد (برای آن پلتفرم در هیچ نسخه‌ی Python wheel ندارد و حدود 5 دقیقه از کد منبع ساخته می‌شد؛ مارکر `sys_platform != 'win32' or platform_machine != 'ARM64'`). روی origin.
3. **morphology** generic (commit `616811e`، روی origin).
4. **threshold** (`threshold`، `otsu_threshold`، `adaptive_threshold`) generic، commit `67099e5` روی origin: `detail::*_mat<T>` برای `uint8_t`، `uint16_t`، `uint32_t`، `float`، `double`؛ `threshold` مقدارها را مستقیم در نوع خودشان مقایسه می‌کند (32 بیت دیگر در float یکی نمی‌شود)؛ otsu تا 16 بیت (`is_tabled_pixel_v`) همان `histogram_mat` عمومی `tone.hpp` با یک دسته برای هر سطح، و برای 32 بیت، float و double 256 دسته بین کمینه و بیشینه در double (نتیجه‌ی 32 بیتی گرد می‌شود)؛ otsu تا 16 بیت برای بیش از 2^31 - 1 مقدار خطا می‌دهد؛ adaptive در `compute_t<T>`. `*_any` حذف شد.
5. **warp** (`warp_affine`، `warp_perspective`) generic، روی origin (`348142a`): `detail::warp_core<T>` برای همان پنج نوع؛ `warp_run` نمونه‌ها را در `F = traits::compute_t<T>` ترکیب می‌کند (`cubic_weights<F>` و `store_value<T, F>` template)؛ 8 بیت، 16 بیت و float همان عملیات قبلی؛ `warp_any` حذف؛ هدر با `traits::if_pixel_mat_t<M>`. تست‌های جدید: `test_16_and_32_bits_and_doubles_match_the_sampler_in_doubles_for_every_edge_mode` و `test_a_32_bit_or_double_picture_is_mixed_in_double_so_no_value_is_lost` (نیم‌پیکسل روی 4294967290 و 4294967294 باید دقیقاً 4294967292 بدهد). mutation: `using F = float` فقط تست دقت را می‌شکند (گرفته شد). ورودی `CHANGELOG.md` (Unreleased، Added) هست.
6. نتیجه‌ی تست: C++ **822 تست پاس، 0 warning** (CMake، `test_stb_cpp`). Python روی این sandbox اجرا نشد (bindingها ساخته نشدند)؛ تأییدش با CI است. هر دو ماژول فقط از API عمومی استفاده می‌کنند که حالا نوع‌های بیشتری می‌پذیرد.

**قالب کار برای هر ماژول بعدی (همان که در threshold و warp استفاده شد):** هسته `template <class T> STB_API detail::*_mat<T>` در هدر و instantiation با یک ماکروی کوچک (`template STB_API ...`) برای پنج نوع در `.cpp`؛ محاسبه در `traits::compute_t<T>`؛ مسیر جدولی تا 16 بیت (`is_tabled_pixel_v`) و پیوسته برای 32 بیت، float، double؛ بسته‌های عمومی هدر با `traits::if_pixel_mat_t`؛ لایه‌های `*_any` و `via_float` حذف شود؛ نتیجه‌ی 8 بیت و float **بیت‌به‌بیت** مثل قبل بماند (تست‌های قدیمی بدون تغییر پاس شوند)؛ تست نوع‌های تازه با مقدارهای دست‌حساب (به‌خصوص 32 بیت نزدیک 4e9 و double که در float خراب می‌شد)؛ mutation (هر خرابی عمدی جدا و با exit code خوانده شود)؛ ورودی `CHANGELOG.md`؛ در پایان patch.

**باز (به ترتیب):**
1. **`colorspace`** (`include/stb/colorspace.hpp`، `src/image/colorspace.cpp` 205 خط، `tests/cpp/test_colorspace.cpp` 286 خط): الان `detail::convert_color_inplace_mat<T>` فقط برای `uint8_t` و `float` (با `traits::if_image_t`) ساخته می‌شود و بقیه از overload با `is_emulated_pixel_v` و `via_float_inplace` می‌گذرند. `.cpp` هنوز خوانده نشده. **سؤال طراحی که قبل از کد باید با کاربر روشن شود:** معنای hue برای 16 و 32 بیت. 8 بیت 256 گام برای دور کامل دارد (`round(turns*256) mod 256`) و رفت و برگشت HSV/HSL تا چند سطح خطا دارد؛ پیشنهاد: مسیر 8 بیت دست‌نخورده بماند، 16/32 بیت و double مثل float در `compute_t` حساب شوند (hue کسری از دور و wrap، ذخیره با گرد و clamp)؛ یا گام hue برابر `max + 1`. (قانون: قبل از هر API جدید اول شرح بده و منتظر تأیید بمان؛ اینجا امضا عوض نمی‌شود ولی معنا برای نوع‌های جدید تصمیم می‌خواهد.)
2. **`metrics`** (`mae`، `mse`، `psnr`، `ssim`، `ssim_map`؛ SSIM در double و فقط پنجره‌های کاملاً داخل تصویر؛ جمع 8 بیت عدد صحیح دقیق است و خروجی نباید به تعداد thread بستگی داشته باشد).
3. مسیر float در **`tone`**.
4. بعد از همه‌ی ماژول‌ها: `traits::is_native_pixel_v`، `is_emulated_pixel_v` و `detail::via_float(_inplace)` حذف شوند (اول `grep` کن چه کسی هنوز استفاده می‌کند؛ `median_filter` و `colorspace` و `metrics` و `tone` را ببین).
5. Python: kindهای `uint16`، `uint32`، `double` در `def_dispatch` (اول API را برای تأیید شرح بده)، تصمیم `(Image, آرایه‌ی uint8)`، و `polybind vendor --check cmake` در CI.
6. **ctoon** همان خط‌لوله‌ی coverage و همان مشکل نهفته‌ی lcov را دارد (آزمایش شد: `native_cli.py` خودش هم با lcov 2.3.2 خطای UNK می‌دهد)؛ همان گام نصب lcov 2.6 را می‌خواهد. هنوز انجام نشده.
7. بنچمارک: مسیر `u16` و `u32` کپی float نمی‌سازد ولی SIMD ندارد؛ `warp` و `threshold` اندازه‌گیری نشده‌اند.

**دام‌های این دور:**
- `cmake -S . -B build` در sandbox فایل `cmake/polybind/VENDORED` را عوض می‌کند: قبل از ساخت patch حتماً `git checkout cmake/polybind/VENDORED`.
- `--filter` در utest فقط **یک** الگو می‌گیرد (علامت `:` برای چند الگو کار نمی‌کند): `./test_stb_cpp --filter='libstb_warp_tests.*'`.
- پیام‌های `libgcov profiling error: checksum` از فایل‌های `.gcda` کهنه‌ی build محلی هستند و به CI ربطی ندارند.
- ساخت: `nproc` این sandbox 1 است؛ با `setsid nohup bash -c '... > /tmp/log 2>&1; echo RC=$? >> /tmp/log'` در پس‌زمینه اجرا و با `sleep` (زیر 300 ثانیه) پیگیری کن. تغییر `warp.hpp` ساخت `test_stb_cpp` را در حدود 3 دقیقه با `-j2` تمام کرد.
- نصب لازم در sandbox: `apt-get install -y cmake lcov` (cmake 3.28)، `pip install --break-system-packages nanobind pytest numpy coverage`. lcov 2.6 برای بازتولید از `https://github.com/linux-test-project/lcov` (تگ `v2.6`) با `make LCOV_NO_DOC=1 LCOV_NO_XS=1 install` نصب شد (در `/usr/local/bin` جلوتر از نسخه‌ی apt).
- GitHub API از sandbox rate-limit می‌شود (403) و لاگ CI را فقط کاربر می‌چسباند.
- کاربر patch را خودش اعمال و commit می‌کند (پیام‌هایی مثل `feat: enhance threshold and morphology support for all pixel types`)؛ patch را با `git diff origin/master` بساز (نه `git add -A`)، و پیش از آن `git fetch` بزن تا ببینی patch قبلی اعمال شده یا نه.

**لینک‌های clone** (همه 200 بودند؛ داخل `/home/claude` clone کن، نه `/tmp`):
- libstb: `git clone https://github.com/mohammadraziei/libstb /home/claude/libstb`
- ctoon: `git clone https://github.com/mohammadraziei/ctoon /home/claude/ctoon`
- httpp: `git clone https://github.com/mohammadraziei/httpp /home/claude/httpp`
- polybind: `git clone https://github.com/mohammadraziei/polybind /home/claude/polybind` (در libstb در `cmake/polybind/` vendored است و فقط با `polybind vendor cmake` ساخته می‌شود؛ پوشه‌ی قدیمی را دستی پاک کن)
- lcov (برای بازتولید خطای UNK): `git clone https://github.com/linux-test-project/lcov /home/claude/lcov-src` (تگ `v2.6`)

**قاعده‌های کاربر (به‌روز):** پاسخ فارسی، کد و کامنت انگلیسی؛ **em dash ممنوع**؛ فقط CMake برای build و تست (نه g++ مستقیم)؛ warning از ریشه رفع شود (نه pragma، flag یا suppression) و CI باید بدون warning تمام شود؛ **در build و CI ترفند و اسکریپت جانبی نه، ابزار را ارتقا بده یا ریشه را درست کن**؛ قبل از پیاده‌سازی API جدید اول شرحش را بنویس و منتظر تأیید بمان؛ سازگاری عقب‌رو مهم نیست (فقط خودش استفاده می‌کند: نام قدیمی بدون alias حذف شود)؛ پیاده‌سازی اصولی و عمومی (`std::is_integral`، `numeric_limits<T>::max()`) نه عدد 8 بیتی سخت‌کد؛ کم‌حوصله و توکن محدود: کوتاه و سریع، خروجی بین دورها بده؛ بعد از **هر گام** patch هر ریپویی که تغییر کرد را بفرست.

---

## ۰هـ. آخرین کار: انواع پیکسل یکسان، `traits.hpp`، فیلترهای generic، reductions (2026-11-29 تا 12-01)

وضعیت: `v0.11.1` ریلیز شد (CHANGELOG: `[0.11.1]` و `[0.11.0]` جدا شدند). بعدش تا commit `b459141` همه‌چیز روی origin است؛ فقط patch آخر (unsharp و pixelize generic) هنوز اعمال نشده. تست: C++ 814، Python 2202، 0 warning.

**قاعده‌ی طراحی کاربر (تازه):** همه‌ی `uint` ها (8، 16، 32 بیت) یک خانواده‌اند (سطح = `level / max`، 0 تا 1 مثل float)؛ الگوریتم‌ها template روی نوع‌اند و کرنل‌های SIMD فقط instantiation یا specialization کد generic هستند (پهنای ثبات از `sizeof`)؛ همه‌ی trait ها در `stb/traits.hpp`؛ هرجا شکل اصولی لازم داشت API قدیمی شکسته می‌شود (بدون alias).

**ساخته شد:**
- `stb/traits.hpp` (فقط به std وابسته): `is_mat_v`، `mat_value_t`، `is_unsigned_pixel_v` (حداکثر `double`-دقیق، یعنی تا 32 بیت)، `is_tabled_pixel_v` (حداکثر 16 بیت) و `is_continuous_pixel_v`، `is_float_pixel_v`، `is_pixel_v`، `compute_t<T>` (`float` برای 8 و 16 بیت و float، `double` برای 32 بیت و double)، `is_pixel_mat_v`، `if_pixel_mat_t`، `if_pixel_mat_mutable_t`، `if_pixel_mat_rvalue_t`.
- `src/image/math_kernels.hpp`: کرنل‌های ردیف (`to_compute_row`، `from_compute_row`، `fir_h_row`، `fir_v_row`، `add_row`، `magnitude_row`) template روی نوع؛ backend ها (baseline، AVX2، scalar) فقط instantiate آن‌ها با ماکرو `STB_MATH_BACKEND` هستند؛ `row_math<F>()` و `convert_math<T, F>()` جای جدول float-محور قدیمی.
- فیلترها یک بار برای `uint8_t`، `uint16_t`، `uint32_t`، `float` و `double`: `convolve`، `gaussian_blur`، `box_blur`، `sobel`، `scharr`، `bilateral_filter`، `guided_filter`، `unsharp_mask`، `pixelize` (function template در `filter.hpp`، exported ها `detail::*_mat<T>`؛ `detail::filter_out_t<T>` یعنی `image8u` برای 8 بیت). `median_filter` روی خود مقدارها (`nth_element`، دقیق تا 32 بیت). `u8` و `float` بیت‌به‌بیت مثل قبل ماندند.
- `tone`: مسیر صحیح یک کد برای `u8` و `u16` (جدول `levels = max + 1`)، `u32` از مسیر پیوسته‌ی float؛ `clahe` روی همه‌ی نوع‌ها 256 bin (درون‌یابی بالای 8 بیت)؛ `histogram(src, bins)` یک template برای همه (پیش‌فرض یک bin برای هر سطح، حداکثر 65536). `gamma_lut` و `levels_lut` template با پیش‌فرض `uint8_t`.
- `mat<T>`: `sum`، `mean`، `min`، `max`، `abs_sum`، `abs_max`، `norm_sq`، نرم‌های ماتریسی هر کانال (`norm1`، `norm_inf`، `norm_fro`، `norm2`، `norm_nuc`، `singular_values`)، `equal`، `allclose`، `diff_inf` (`src/image/reduce.cpp`؛ در Python روی `Image`)؛ مثال‌ها به‌جای `std::accumulate` و `std::equal` از آن‌ها استفاده می‌کنند.

**باز (به ترتیب پیشنهادی):**
1. ماژول‌های `morphology`، `threshold` (`otsu_threshold`)، `warp`، `colorspace`، `metrics` و مسیر float در `tone` را مثل فیلترها template کنیم (`compute_t`)؛ بعدش `traits::is_native_pixel_v`، `is_emulated_pixel_v` و `detail::via_float` حذف شوند (`median_filter` و این ماژول‌ها هنوز از آن‌ها استفاده می‌کنند).
2. Python: kind های `uint16`، `uint32` و `double` در `def_dispatch` (اول API را برای تأیید شرح بده)؛ تصمیم `(Image, آرایه‌ی uint8)`؛ `polybind vendor --check cmake` در CI.
3. بنچمارک: مسیر `u16` و `u32` دیگر کپی float نمی‌سازد ولی SIMD ندارد؛ `singular_values` و `norm_nuc` (Jacobi) برای تصویر بزرگ گران‌اند. هیچ‌کدام اندازه‌گیری نشده.

**دام‌ها:** ساخت کامل با CMake حدود 8 دقیقه است؛ در پس‌زمینه با `setsid nohup` اجرا کن و هر دستور را زیر 300 ثانیه نگه دار. `pkill -f` اگر الگو در خود دستور باشد شل خودت را می‌کشد (از `[p]attern` استفاده کن). قبل از ساخت patch حتماً `git stash; git pull --ff-only; git stash pop` (اگر origin جلو رفته باشد diff تغییرات او را برمی‌گرداند)، با `git diff --cached --binary origin/HEAD` و تأیید TREE_OK روی clone تازه. mutation را با اسکریپت پس‌زمینه بزن، exit code را بخوان (فقط خط‌های `FAILED` کافی نیست؛ crash هم «گرفته شده» است) و هر mutation را جدا اجرا کن (دو ساخت همزمان روی یک build dir خراب می‌کند).

---

## ۰د. آخرین کار: روال docs مثل httpp (2026-11-28)

به خواسته‌ی صاحب پروژه: `docs/` قدیمی دور ریخته شد، `docs/site` از httpp کپی و با sed به libstb تبدیل شد، بعد بقیه اصلاح شد. جزئیات و دلیل‌ها در `docs/adr/0004-docs-site.md`.
- نگه داشته شد: `docs/guide.md`، `docs/adr/`، `docs/images/` (README، تست‌ها و کامنت‌های کد بهشون لینک دارن) و بنچمارک‌ها به‌شکل یک فصل (`docs/benchmarks/`، ۹ صفحه، کامپوننت‌ها در `src/components/benchmarks/Sections.tsx` از `benchmarks/outputs/benchmark.json`؛ `Bench` httpp فرمت دیگه‌ای می‌خونه).
- مثال‌ها: `examples/<topic>/{python,cpp}/main.*` + README (خط `Inputs:` و برای سه topic‌ی Interop خط `Python only:`)؛ عکس‌ها و خروجی چاپی صفحه‌ها توی CI از اجرای همین مثال‌ها ساخته می‌شن (`prepare.py figures`)، کامیت نمی‌شن؛ `tests/python/test_examples.py` چاپ و بایت‌های C++ و Python رو یکی می‌خواد. ۳۲ topic در ۸ فصل نوشته شده؛ اسکریپت‌های شماره‌دار قدیمی `examples/python` و `examples/cpp` و `STB_BUILD_EXAMPLES` حذف شدن.
- CI: job `build-docs` در `cmake.yml` سایت رو می‌سازه و artifact `cmake-documentation` می‌ده؛ `deploy-pages` در orchestrator همراه coverage منتشرش می‌کنه (pages.yml جدا نذاشتم تا coverage گم نشه).
- حذف‌شده: Doxygen، Sphinx، `docs/snippets`، `STB_BUILD_DOCS`، هدف‌های `stb_docs*`، `make_showcase.py`، صفحه‌ی اصلی قدیمی (landing) و قالب‌های `libstb-docs.css`.
- **باز:** فقط درس resize هست؛ مرجع API نداریم؛ صفحه‌ی اصلی و رنگ‌ها توی مرورگر دیده نشدن؛ اولین اجرای CI و deploy دیده نشده.

## ۰ج. آخرین کار: subsetter و font::embedding (2026-11-27)

برای embed واقعی فونت در PDF (novasvg: `--pdf-text outlines|embed`، پیش‌فرض outlines). API با تأیید کاربر:
- `font::embedding()` یک `font_embedding` می‌دهد: `permission()` (installable، restricted، preview_print، editable؛ سخت‌گیرانه‌ترین بیت)، `subsetting_allowed()` (بیت ۸ fsType)، `bitmap_only()` (بیت ۹)، `fs_type()`. فقط گزارش است؛ تصمیم با فراخواننده.
- `subsetter(font).glyph(g)/glyphs(v).run()` یک `font_subset` می‌دهد: `data()` (یک `.ttf` کامل)، `glyph_count()`، `new_index(old)` (`absent` اگر نباشد). `supported()`: فقط glyf (نه CFF) و بدون variation اعمال‌شده (فونت variable در مقدار پیش‌فرض کار می‌کند). glyphها دوباره شماره می‌خورند (glyph 0 همان .notdef؛ اجزای composite اضافه و داخل composite بازنویسی می‌شوند).
- جدول‌ها: head، hhea، maxp، hmtx، loca، glyf، cvt/fpgm/prep (اگر باشند) و یک cmap خالی (یک segment 0xFFFF؛ **انحراف از پیشنهاد اولیه**: بدون آن `font::from_memory` خود libstb فایل را نمی‌پذیرد). بدون GSUB، GPOS، kern، name، post، OS/2.
- کد: `src/font/truetype/subset.cpp` (هسته)، `font.cpp` (لایه‌ی نازک)، `include/stb/font.hpp`. پایتون: `Font.embedding`، `Font.can_subset`، `Font.subset(glyphs)` (`FontEmbedding`، `FontSubset`).
- تست: `tests/cpp/test_font_subset.cpp` (11 تست، Vazirmatn با 785 composite، فونت خراب، checksum استاندارد، loca) و `tests/python/test_font_subset.py` (مقایسه با fontTools: همان outline بعد از decompose و همان advance). gate: C++ 767 تست پاس، Python 2093 پاس و 18 skip، ASAN/UBSAN تمیز، بدون warning.
- **باز:** subset برای CFF و برای نمونه‌ی variable (نوشتن glyf از outlineهای instance)؛ trim کردن glyph تا انتهای واقعی؛ فشرده‌کردن hmtx (advanceهای تکراری آخر). گام بعد: سمت novasvg (enum `pdf_text`، `Identity-H` با CID = new_index، `FontFile2`، `/ToUnicode`؛ فونتی که `restricted` یا `bitmap_only` یا `!supported()` است به outline برمی‌گردد).
- یک باگ حین کار: درج اولیه‌ی ۴ بایت خالی داخل حلقه (نه بعد از آن) باعث می‌شد glyph 0 چهار بایتی شود و fontTools خطا بدهد؛ تست «هر glyph یا خالی است یا ≥10 بایت» همین را می‌گیرد.

## ۰الف. در جریان: طراحی بایندینگ (2026-11-21)

- جزئیات و آزمایش در **`binding.md`** (ریشه‌ی ریپو). خلاصه: Python باید سه ورودی را بشناسد (`Image`، آرایه‌ی uint8، آرایه‌ی float32) و هر چیز دیگر خطا بدهد؛ دسته‌بندی بومی nanobind با `.noconvert()`؛ `*_inplace` تابع جدا مثل C++ و زنجیره‌ای (برمی‌گرداند خودِ شیء)؛ `inplace=` حذف می‌شود.
- **باگ موجود:** آرایه‌ی uint8 مستقیم به `stb.equalize` و ... بی‌صدا به float32 با مقدارهای ۰ تا ۲۵۵ تبدیل می‌شود و نتیجه غلط است (`noconvert` هیچ‌جا نیست).
- **۱الف پیاده شد** (2026-11-23؛ جزئیات در `binding.md` بخش ۷): شانزده `*_inplace` با سه ورودی، `polybind` vendored، `inplace=` حذف. **باز:** ۱ب (همین قاعده روی ۲۷ تابع غیردرجا؛ باگ تبدیل بی‌صدا آن‌جا هنوز هست) و کلاس `Mat` (مرحله‌ی ۲).

## ۰. آخرین کار: یکی‌کردن open/decode/loader بین C++ و Python (2026-11-20)

- **C++**: `loader::orient()` شد `loader::exif_orient()` (`image::orient(int)` همان ماند: عدد EXIF را می‌گیرد). `image::open(path)` و `image::decode(data, size)` ماندند.
- **Python**: `Image.open(path)` فقط مسیر می‌گیرد (با bytes، `TypeError` که می‌گوید `Image.decode`)؛ `Image.decode(data)` جدید است؛ کلاس `Loader` (همان زنجیره‌ی C++: `format`, `flip`, `exif_orient`, `max_bytes`, `run`) به `stb::loader` وصل شد و بافر bytes را نگه می‌دارد؛ کلیدواژه‌ی `orient=` در `open`/`decode`/`imread` شد `exif_orient=`. هیچ alias قدیمی نگه داشته نشد (کاربر گفت سازگاری مهم نیست، فقط خودش استفاده می‌کند).
- **`image_info`** حالا فیلد `orientation` دارد (جهت EXIF؛ ۱ اگر نباشد یا خراب باشد، و هرگز نمی‌اندازد). تابع آزاد `exif_orientation` رفت و شد `detail::exif_orientation` (اسکنر پشت `image_info` و `loader::exif_orient()`). `image_info::read` شد `read_bytes`، کنار `read_file`. در Python: `ImageInfo.read_file(path)` / `ImageInfo.read_bytes(data)` (خطای `TypeError` برای نوع اشتباه)، فیلد چهارم `orientation` (پس `iminfo(x)` چهارتایی است)، `iminfo` میان‌بُر چندریخت ماند، و `libstb.exif_orientation` حذف شد.
- **warp**: enum `interpolation` شد `interpolation_method` و پارامتر `interpolation` (به‌جای `interp`)؛ در Python `InterpolationMethod` (بود `Interpolation`) و `size=(w, h)` شد `out_width`/`out_height` (صفر یعنی اندازه‌ی منبع، برای هر بعد جدا). C++ از قبل `out_width/out_height` داشت.
- `canny_mat`، `threshold_mat`، `otsu_threshold_mat` و `adaptive_threshold_mat` رفتند به `namespace detail` (کار اصلی پشت `canny`/`threshold`/...؛ API همان اسم‌های بدون پسوند است). رفتار عوض نشد.
- فلگ CLI `libstb convert --orient` عمداً دست نخورد (اگر خواستید، `--exif-orient`).
- تست: `tests/python/test_loader.py` (جدید)؛ gate: C++ 748 تست، Python 1881 پاس و 16 skip، بدون warning؛ ساخت با CMake (`build_python`، `stb_test_cpp`، `STB_BUILD_EXAMPLES=ON`).

## ۰ب. کار قبلی: فونت variable (2026-11-18)

`font::axes()`، `with_variation(tag, value)`، `with_weight(weight)` و `font_face_info::weight_min/weight_max` (پایتون: `Font.axes`، `with_variation`، `with_weight`، `FontAxis`). کد در `src/font/truetype/variation.cpp`: `fvar`، `avar`، `gvar` (با IUP) و `HVAR` (یا نقاط فانتوم `gvar`). `face` فقط نمای بایت‌ها را نگه می‌دارد، پس نمونه‌ی جدید با `impl::base` بایت‌های فونت اصلی را زنده نگه می‌دارد. تست: `tests/cpp/test_font_variable.cpp` (هر glyph در برابر نمونه‌های static ی fontTools، به‌علاوه‌ی تست جدول خراب) و `tests/python/test_font_variable.py`؛ فونت‌ها subset ی Open Sans (OFL) در `tests/data`. نتیجه: 743 تست C++ و 1853 تست Python پاس، ASAN/UBSAN روی 101 تست فونت سبز (کل مجموعه زیر sanitizer اجرا نشد).
اعمال نمی‌شود: kerning (GPOS)، `MVAR`، left side bearing، CFF2. advance ی `.notdef` در فایل `instancer` با HVAR نمی‌خواند: مرجع‌ها از HVAR ی خود فونت (fontTools `getGlyphSet(location=...)`) تصحیح شده‌اند.
`font_face_info` دو فیلد جدید دارد، پس `FontFaceInfo` و `SystemFont` ی پایتون هم؛ تست‌های قدیمی `test_font_info.py` با همین مقدارها به‌روز شدند.

## ۱. وضعیت ریپو

- ریپو `mohammadraziei/libstb`، شاخه‌ی `master` (public: `git clone https://github.com/mohammadraziei/libstb`). در این چت دور ۱ (median، unsharp، pixelize، تبدیل رنگ، معیارها) و دور ۲الف (threshold، morphology، components، canny، scharr) ساخته شد.
- دور ۱ و رفع‌های CI از طریق `git am` به origin رفتند (commitهای `feat(image): median_filter...`، `fix(windows): export the explicit instantiations...`، `ci(emulate)...`). **دور ۲الف** روی origin هست (commit `628d77e`، محتوای کد با commit محلی من یکی بود) و بعد از آن commit هشت blend mode جدید (`3c95a7c`). در این چت origin در شاخه‌ی محلی merge شد (commit `Merge origin/master into master`؛ فقط `CHANGELOG.md` و `handoff.md` conflict داشتند) و 702 تست C++ با CMake پاس شد. قبل از هر کار جدید دوباره `git fetch origin && git log --oneline origin/master -5` بزن.
- کاربر **merge** می‌خواهد (نه rebase) و قبل از هر کار جدید از origin به‌روز می‌شود. هرگز `git add -A` نزن؛ فقط مسیرهای مشخص (`include src tests CMakeLists.txt CHANGELOG.md handoff.md ...`). در sandbox build را بیرون از ریپو بگیر (`/home/claude/build`، `/home/claude/build_py`) تا zip تمیز بماند.
- `checklist.md` هیچ بخشی برای پردازش تصویر ندارد (بخشی که قبلاً نوشتم حذف شد؛ عمدی بود یا نه را نمی‌دانم): قبل از اضافه کردن بپرس.

## ۲. قاعده‌های کاربر (حتماً رعایت شود)

- پاسخ فارسی. **em dash (U+2014) ممنوع** (کد، متن، commit، مستندات): دونقطه، ویرگول، پرانتز یا `-`.
- فقط **CMake** برای build و تست، هرگز `g++` مستقیم.
- **قبل از پیاده‌سازی هر API جدید، API پیشنهادی را بنویس و منتظر تأیید بمان.** کاربر نظر می‌دهد (مثلاً نام `threshold` ماند، نه `scaled_step`؛ توابع قالبی با instantiation در `.cpp` و trait پروژه `traits::if_image_t`، نه `mat<T>` خالی).
- warning (gcc و MSVC) از ریشه رفع شود، نه با pragma یا flag. CI باید بدون warning تمام شود.
- تحویل: **zip کل پروژه** با `present_files` (قاعده‌ی دائمی). کاربر گاهی صریح «patch am بده» می‌خواهد: `git format-patch -1 --stdout` روی `origin/master` (یک commit، بدون merge commit)، و در یک clone تمیز با `git am` امتحانش کن.
- وقتی CI شکست می‌خورد کاربر لاگ را می‌چسباند (اغلب ناقص: بدون traceback). دنبال علت واقعی بگرد، حدس را با آزمایش بسنج (این چت: خطای ویندوز، و `emulate`).
- در API عمومی `std::shared_ptr` نباشد. کاربر `stb::format` و `stb::file::path` را نخواست. ویندوز: `near`، `far`، `small`، `min`، `max` را اسم نگذار. `scipy` و `scikit-image` در تست‌ها اختیاری‌اند (`pytest.importorskip`).

## ۳. نقشه‌ی پردازش تصویر (همه در namespace `stb`)

| هدر | چه دارد |
|---|---|
| `mat.hpp`، `image.hpp` | `mat<T>` (`mat8u`، `mat32f`، `mat32i`)، `image8u`، traits: `if_image_t<M>`، `if_image_rvalue_t<M>`، `mat_value_t<M>`، `cast<To>` |
| `tone.hpp` | histogram، equalize، auto_contrast، match_histogram، gamma، levels، LUT |
| `filter.hpp` | convolve، gaussian/box blur، sobel، **scharr**، magnitude، **median_filter**، **unsharp_mask**، **pixelize**، **canny** |
| `colorspace.hpp` | `convert_color` (rgb، hsv، hsl، ycbcr) |
| `metrics.hpp` | mae، mse، psnr، ssim، ssim_map |
| `threshold.hpp` | threshold، otsu_threshold، adaptive_threshold |
| `morphology.hpp` | structuring_element، erode، dilate، morph_open، morph_close، morph_gradient، top_hat، black_hat |
| `components.hpp` | connected_components (ماسک یا نقشه‌ی برچسب) |
| `superpixel.hpp` | SNIC و غیره (از components استفاده می‌کند) |
| `src/image/plane.hpp` | داخلی: `resolve`، `padded_plane` |

قرارداد (همه‌جا یکسان): `template <class T> STB_API ... *_inplace<T>` صادرشده، instantiation در `.cpp` برای `std::uint8_t` و `float` با **`template STB_API ...`** (MSVC بدون `STB_API` روی instantiation صریح نماد را صادر نمی‌کند: LNK2019). بسته‌های هدر inline (copy و rvalue). کار موازی با `utils::parallel_for` و ثابت‌های ns به‌عنوان کف؛ نتیجه به تعداد thread بستگی ندارد (جمع‌ها به ترتیب ثابت). cppهای عددی در لیست بدون FMA در `CMakeLists.txt` (`-ffp-contract=off`). NaN و بازه: float خوانده‌شده 0 تا 1، 8 بیت تقسیم بر 255.

Python: `src/bindings/python/bind_filter.cpp` (توابع `bind_tone`، `bind_image_ops`، `bind_segmentation`؛ کمک‌ها `image_form`، `run_f32`، `view_of`، `edge_of`، `to_enum`، `mask_image`)؛ نام‌ها در `src/bindings/python/libstb/__init__.py` صادر می‌شوند. ماسک‌ها `Image` خاکستری برمی‌گردند. اسم‌های Python و C++ یکی‌اند (`libstb.open` پر است، پس `morph_open` و `morph_close`).

## ۴. build و تست در sandbox

- `apt-get install -y cmake g++ ninja-build qemu-user` (pip: `pip install --break-system-packages nanobind pytest`؛ numpy، scipy، scikit-image، pillow از قبل هست؛ `g++-14` هم از apt).
- C++: `cmake -S libstb -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTB_BUILD_PYTHON=OFF`، بعد `timeout 280 cmake --build build --target stb_test_cpp` (هم می‌سازد و هم اجرا می‌کند؛ بیلد کامل بیش از یک فراخوانی طول می‌کشد: همان دستور را تکرار کن). اجرای مستقیم: `./build/tests/cpp/test_stb_cpp --filter=libstb_canny_tests.*`.
- Python: `cmake -S libstb -B build_py -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTB_BUILD_PYTHON=ON -DSTB_BUILD_TESTS=ON`، `--target build_python`، تست: `cd build_py/python/install && python3 -m pytest /home/claude/libstb/tests/python -p no:cacheprovider -q`.
- شبیه‌سازی CPU بدون AVX: در همان پوشه‌ی install، `qemu-x86_64 -cpu Nehalem $(which python3) -c "import libstb; print(libstb.simd_backends())"` باید `['sse2', 'scalar']` بدهد.
- دام‌ها: `touch a/{b,c}.cpp` زیر `sh` فایل brace می‌سازد (`bash -c` بزن)؛ `std::vector<T> v(std::size_t(n));` most vexing parse است (مقدار را اول در یک `const std::size_t` بریز)؛ utest: `ASSERT_EQ` روی string کار نمی‌کند، `EXPECT_NEAR/LT/LE/GT` هست. فقط `grep` روی خروجی با نام‌های تست که شامل `error` است را با `-A` کوتاه کن.

## ۵. CI

- `.github/workflows/wheels.yml`: job `emulate` به `ubuntu-24.04` پین شد (دلیل: `ubuntu-latest` بین 2026-10-19 و 2026-11-19 به Ubuntu 26.04 می‌رود و userland آن CPU نسل x86-64-v3 می‌خواهد؛ حتی `python -c pass` زیر `qemu -cpu Nehalem` می‌مرد). گام تشخیصی `if: failure()` و `tests/tools/find_wide_instructions.py` (روی wheel strip شده اسم توابع محلی گم است، نتیجه‌اش را قطعی نگیر).
- ویندوز: خطای LNK2019 برای `*_inplace<T>` با `STB_API` روی instantiationها رفع شد. کد دور ۲الف روی MSVC هنوز دیده نشده: اگر CI warning یا خطا داد، لاگ را کاربر می‌آورد.
- مسئله‌ی جدا و بررسی‌نشده: ریپوی دیگر `httpp`، job macOS، تست `test_file_browser.py::test_zip_of_a_folder_and_of_chosen_names_reads_back_with_zipfile` شکست خورد (لاگ فقط خط `FAILED` داشت). کاربر گفت «فعلاً نه».
- تست‌های مقایسه‌ای scipy و scikit-image در CI skip می‌شوند (در extra تست نیستند): تصمیمی گرفته نشده.

## ۶. بعدی و سؤال‌های باز

- **دور ۲ب** تموم شد: CLAHE، `bilateral_filter`، `guided_filter`، `warp_affine` و `warp_perspective` (`stb/tone.hpp`، `stb/filter.hpp`، `stb/warp.hpp`؛ همه در Python؛ C++ 730 تست و Python 1845 تست پاس). مونده: دور ۳ (دیترینگ و پالت، QOI/GIF، ردیابی مرز به `stb::outline`، QR؛ WebP جدا و آخر). superpixel هم تموم شد: `superpixel_method::sicle` (SICLE از روی مقاله، DISF حالت خاصشه؛ کد مرجع DISF تحت OSL-3.0 خونده نشد). جزئیات و دو اضافه‌ی ما نسبت به مقاله (شکستن تساوی با هش موقعیت، و نگه داشتن «همزاد» هر seedِ حذف‌شده) توی `CHANGELOG.md` هست؛ C++ 736 تست و Python 1854 تست پاس. API جدید بعد از تأیید یا «برو جلوتر» ساخته می‌شه. کاربر آخر کار فقط **یک** فایل patch می‌خواد (نه چندتا) و آخرین commit خودش رو می‌گه که patch روش ساخته بشه.
- **قرارداد API (تصمیم کاربر):** هیچ `struct …_options`ی وجود نداره و نباید ساخته بشه. پارامترهای اصلی توی سازنده‌ی یه کلاس کوچیکه و هر تنظیم اختیاری یه تابعِ زنجیره‌ای‌ه که خود شیء رو برمی‌گردونه (نسخه‌ی `&` و `&&`)، و آخرش یه تابع کار رو انجام می‌ده. اعتبارسنجی همون‌جا که مقدار داده می‌شه (`invalid_argument`). سازنده‌ای که ارجاع نگه می‌داره، موقت رو با `= delete` رد می‌کنه. کلاس‌ها: `superpixel(...).run()`، `loader(...).run()`، `resizer(...)`، `painter(...).fill()/.stroke()`، `shaping(...).run()`. پایتون با آرگومان کلیدی همون کار رو می‌کنه.
- بنچمارک نداریم (ثابت‌های ns اندازه‌گیری نشده؛ `median_filter` روی float برای radius بزرگ O(r^2) است). اندازه‌ی wheel بعد از این دورها اندازه‌گیری نشده.
- `docs/guide.md` و `README.md` درباره‌ی این قابلیت‌ها چیزی ندارند (CHANGELOG و handoff به‌روزند).
- `Components` را با `SuperpixelMap` ترکیب نکرده‌ام. ویندوز، macOS و ARM را خودم اجرا نکرده‌ام.

---

# handoff: دور ۲الف تمام شد (threshold، morphology، components، canny، scharr)، 2026-11-17

**این بخش را اول بخوان؛ زیرش handoff دور ۱ و قبل از آن است و معتبر است.**

## چه ساخته شد (API را کاربر تأیید کرد؛ قالبی با instantiation در cpp و `STB_API` روی آن)

- **`stb/threshold.hpp`**: `threshold(src, t, invert)` (255 وقتی `src > t`)، `otsu_threshold(src)` (مثل `skimage.threshold_otsu`، اولین بیشینه؛ float: 256 دسته بین min و max متناهی، خروجی مرکز دسته)، `adaptive_threshold(src, radius, offset, method, invert, edge)` (`src > local - offset`؛ میانگین یا گاوسی با sigma `0.3r+0.5` مثل OpenCV؛ اختلاف زیر `1e-5` برابر حساب می‌شود تا تصویر یکنواخت نویز نشود). ورودی یک کاناله، خروجی ماسک `mat8u` با 0/255. هسته‌ها `threshold_mat<T>` و `otsu_threshold_mat<T>` و `adaptive_threshold_mat<T>`؛ بسته‌های هدر روی `M` با `traits::if_image_t<M, ...>` و `traits::mat_value_t<M>`.
- **`stb/morphology.hpp`**: `structuring_element(shape, w, h)` (rect، ellipse از میان وسط چهار ضلع، cross؛ ابعاد فرد)، `erode`، `dilate`، `morph_open`، `morph_close`، `morph_gradient`، `top_hat`، `black_hat` (سه شکل مثل tone؛ `*_inplace<T>` صادرشده برای erode، dilate، gradient، hats؛ open و close فقط ترکیب inline). هر تعداد کانال، هر `edge_mode`، پیش‌فرض clamp. مستطیل کامل جداپذیر (w+h مقایسه)، بقیه یکی برای هر عضو. **نام `open`/`close` به `morph_open`/`morph_close` تغییر کرد** (`libstb.open` در Python تکراری بود و `stb::close` در C++ `::close` را پنهان می‌کرد). تفاضل‌ها اشباع‌اند (هرگز زیر 0 نمی‌روند؛ با clamp روی مرز open می‌تواند بالاتر از تصویر باشد).
- **`stb/components.hpp`**: `connected_components(mask)` و `connected_components(mat32i labels)` (برچسب منفی پس‌زمینه). `components{labels, count, stats}`؛ شماره‌گذاری به ترتیب اولین مقدار در پیمایش سطری (برابر `scipy.ndimage.label`)، تک‌threadی. `superpixel.cpp` حالا از همین استفاده می‌کند (کد flood fill خودش حذف شد).
- **`filter.hpp`**: `scharr` کنار `sobel`، و `canny(src, low, high, sigma)`: luma برای 3 و 4 کانال (2 و 5+ خطا)، blur، Sobel، thinning با 4 جهت بدون atan (`strict` سمت اول)، hysteresis هشت‌همسایه. حدها کسری از پله‌ی کامل (بزرگی Sobel تقسیم بر 4)؛ بعد از blur با sigma 1 یک پله‌ی کامل حدود 0.62 می‌شود.
- **`src/image/plane.hpp`** (داخلی): `resolve` و `padded_plane(src, k, rx, ry, edge)` مشترک بین median و morphology (از `filter.cpp` بیرون آمد).
- **Python** (`bind_filter.cpp`، تابع `bind_segmentation`): `MorphShape`، `AdaptiveMethod`، `Connectivity`، `scharr`، `threshold`، `otsu_threshold`، `adaptive_threshold`، `structuring_element`، هفت تابع morphology (تابع ماژول روی Image و float32 و متد Image با `inplace=`)، `Components` (`labels` int32 فقط‌خواندنی، `count`، `stats` آرایه‌ی float64 با ستون‌های area, x, y, width, height, cx, cy)، `connected_components`، `canny`. ماسک‌ها همیشه `Image` خاکستری برمی‌گردند.
- **CMake**: چهار cpp جدید به لیست بدون FMA اضافه شدند.

## تست

- C++: 701 تست پاس (جدید: `test_threshold.cpp`، `test_morphology.cpp`، `test_components.cpp`، `test_canny.cpp`، بخش scharr در `test_filter.cpp`). Python: 1783 پاس و 16 skip. `tests/python/test_segmentation.py` با scipy (morphology و label به‌صورت دقیق برای همه‌ی edge modeها)، scikit-image (Otsu دقیق، Canny با هم‌پوشانی روی حلقه‌ی یک دیسک) مقایسه می‌کند. در CI این‌ها skip می‌شوند چون scipy و scikit-image در extra تست نیستند (تصمیمی گرفته نشده).
- بدون warning در gcc 13.

## دام‌ها (دوباره نیفت)

- هر `template` صریح باید `STB_API` داشته باشد (MSVC: LNK2019).
- `std::vector<T> v(std::size_t(w));` با `w` نام یک متغیر، vexing parse است: اول مقدار را در یک `const std::size_t` بریز.
- `touch a/{b,c}.cpp` زیر `sh` فایل با نام brace می‌سازد: `bash -c` بزن.
- sandbox: `cmake` و `g++-14` و `qemu-user` را باید apt نصب کرد؛ زیر `qemu -cpu Nehalem` همه‌ی تست‌ها در CI کار می‌کنند (runner `emulate` روی ubuntu-24.04 پین است).

## باز

- دور ۲ب تمام شد (CLAHE، `bilateral_filter`، `guided_filter`، `warp_affine`/`warp_perspective`)؛ مونده superpixel (DISF/SICLE) و دور ۳.
- شیء `Components` را با `SuperpixelMap` ترکیب نکرده‌ام (`connected_components` فقط Image و آرایه‌ی int32 می‌گیرد).
- ثابت‌های ns جدید (`member_ns`، `compare_ns`، `thin_ns`) کف‌اند و اندازه‌گیری نشده‌اند. بنچمارک ندارند.

---

# handoff: دور ۱ تمام شد (median، unsharp، pixelize، تبدیل رنگ، معیارها)، 2026-11-15

**این بخش را اول بخوان؛ زیرش handoff قبلی (tone، parallel، mat، فیلترها، superpixel، novasvg، ...) است و هنوز معتبر است.**

## چه ساخته شد (API را کاربر تأیید کرد)

- **`include/stb/filter.hpp` / `src/image/filter.cpp`**: `median_filter(src, radius 1..1000, edge)` (`mat8u` برمی‌گرداند `image8u`، `mat32f` برمی‌گرداند `mat32f`؛ 8 بیتی با هیستوگرام لغزان، float با `nth_element` و NaN آخر مرتب می‌شود)، `unsharp_mask` و `pixelize` به قالب tone (`*_inplace` قالبی، instantiate برای `uint8_t` و `float` آخر `filter.cpp`، شکل‌های copy و rvalue در هدر). `unsharp_mask`: `src + amount*(src-blur)`، threshold کسری از بازه (0 تا 1)، خروجی clamp، alpha دست‌نخورده، یک کپی float لازم دارد. `pixelize`: بلوک‌های لبه کوچک‌ترند؛ رنگ با وزن alpha و alpha میانگین ساده (8 بیتی: جمع صحیح و گرد به نزدیک‌ترین)، بلوک بدون opacity میانگین ساده می‌گیرد.
- **`include/stb/colorspace.hpp` / `src/image/colorspace.cpp`**: `enum class color_space {rgb, hsv, hsl, ycbcr}`، `convert_color_inplace<T>` (فقط declaration در هدر) و فرم‌های copy و rvalue. 3 یا 4 کانال (gray و gray+alpha و 5+ کانال `invalid_argument`)، alpha دست‌نخورده. 8 بیتی: hue با 256 گام برای دور کامل (`round(turns*256) mod 256`)، بقیه 0..255؛ float: همه 0..1 و hue کسری از دور و wrap می‌شود؛ YCbCr همان BT.601 تمام‌بازه‌ی JPEG. رفت و برگشت HSV/HSL روی 8 بیتی تا چند سطح خطا دارد (تست: حداکثر 6)؛ YCbCr حداکثر 3.
- **`include/stb/metrics.hpp` / `src/image/metrics.cpp`**: `mae`، `mse`، `psnr`، `ssim`، `ssim_map` برای `mat8u` و `mat32f`. همه کانال‌ها (alpha هم) حساب می‌شوند. SSIM مثل `skimage.structural_similarity(gaussian_weights=True, sigma=1.5, use_sample_covariance=False)`، فقط پنجره‌های کاملاً داخل تصویر، نقشه `(w-10) x (h-10)`، حساب در double؛ تصویر کوچک‌تر از 11x11 خطا می‌دهد. جمع 8 بیتی عدد صحیح دقیق، float جمع جزئی هر ردیف و بعد ردیف‌ها به ترتیب، پس نتیجه به تعداد thread بستگی ندارد.
- **CMake**: `colorspace.cpp` و `metrics.cpp` به لیست بدون FMA (`-ffp-contract=off -fno-math-errno`) اضافه شدند.
- **Python** (`bind_filter.cpp`، تابع `bind_image_ops`): `ColorSpace`، `median_filter`، `unsharp_mask`، `pixelize`، `convert_color`، `mae`، `mse`، `psnr`، `ssim`، `ssim_map` (تابع ماژول روی `Image` و float32، و متد `Image` با `inplace=True` برای unsharp/pixelize/convert_color؛ رشته‌ی `"hsv"` هم قبول است). exportها در `libstb/__init__.py`.

## تست

- C++: 661 تست پاس (جدید: `test_metrics.cpp`، `test_colorspace.cpp`، و بخش آخر `test_filter.cpp`). Python: 1744 پاس و 16 skip (uharfbuzz، torch، pytest_memray نصب نبود). `tests/python/test_image_ops.py` با scipy (median، gaussian)، scikit-image (psnr، ssim) و colorsys (hsv/hsl) مقایسه می‌کند؛ این‌ها اختیاری‌اند (`importorskip`).
- بدون warning در بیلد gcc 13 (`-Wall -Wextra -Wpedantic`). MSVC و ARM روی CI تست نشدند.

## باز

- **CI ویندوز (LNK2019 برای 16 `*_inplace<T>`)**: علت پیدا شد و رفع شد: instantiation صریح قالب‌ها (`template void f<T>(...)` آخر `tone.cpp`، `filter.cpp`، `colorspace.cpp`) `STB_API` نداشت؛ MSVC روی instantiation صریح dllexport را از declaration به ارث نمی‌برد، پس نماد از `stb.dll` صادر نمی‌شد و ماژول Python لینک نمی‌شد. حالا `template STB_API void f<T>(...)`. (احتمالاً همین علت شکست #165 هم بود: tone از قبل همین الگو را داشت.) هر قالب `*_inplace` جدید باید همین را داشته باشد.
- **CI `wheel / emulate` (`Illegal instruction` زیر `qemu -cpu Nehalem`)**: علت احتمالی: `ubuntu-latest` بین 2026-10-19 و 2026-11-19 به Ubuntu 26.04 می‌رود (لاگ بسته‌های `amd64v3` نصب می‌کرد) و کتابخانه‌های سیستمش برای x86-64-v3 ساخته شده‌اند، پس حتی Python پیش از بارگذاری libstb روی Nehalem می‌میرد (faulthandler هم چیزی چاپ نکرد). اسکن wheel در #169 سه «تابع خاطی» نشان داد، ولی wheel strip شده است و اسم توابع محلی (کرنل‌های AVX2) ندارد؛ همان اسکن روی کپی strip شده‌ی ساخت سالم خودم هم سه موردِ مشابه می‌دهد، پس نتیجه‌ی آن بی‌اعتبار است (اسکریپت حالا این را چاپ می‌کند). رفع: `emulate` روی `runs-on: ubuntu-24.04` پین شد و گام تشخیصی `/bin/true` و `python -c pass` را زیر Nehalem جدا امتحان می‌کند. اگر بعد از پین هنوز بمیرد، خروجی همان گام را بیاور.
- دور ۱ تمام است. گام بعد طبق برنامه: دور ۲ (`bilateral_filter`، `guided_filter`، Scharr، Canny، آستانه‌گذاری، morphology، connected components عمومی، warp، CLAHE). هر API اول پیشنهاد و منتظر تأیید.
- `checklist.md` هنوز بخش پردازش تصویر ندارد (سؤال بی‌پاسخ)، تغییرش نداده‌ام.
- هنوز بنچمارک ندارند (`median_filter` روی float برای radius بزرگ کند است: O(r^2) برای هر مقدار؛ اگر لازم شد روی float هم به الگوریتم هیستوگرام/مرتب‌شده‌ی لغزان برو).
- ثابت‌های ns (`median_u8_ns` و ...) کف‌اند و اندازه‌گیری نشده‌اند.
- sandbox: `touch a/{b,c}.cpp` زیر `sh` فایل‌های با نام brace واقعی می‌سازد؛ در `bash -c` بزن.

---

# handoff: دور ۱ گام اول (tone)، parallel عمومی، رفع sanitizer و lcov، 2026-11-15

**این بخش را اول بخوان؛ زیرش handoff قبلی (mat، فیلترها، superpixel، novasvg، ...) است و هنوز معتبر است.**

## چه ساخته شد

- **tone** (`include/stb/tone.hpp`، `src/image/tone.cpp`): `histogram`، `equalize`، `auto_contrast`، `match_histogram`، `gamma`، `levels`، `gamma_lut`، `levels_lut`، `apply_lut`. ورودی `image8u`/`mat8u` یا `mat32f` (float بین 0 و 1) با 1 تا 4 کانال و **همان نوعی که داده شده برگردانده می‌شود**؛ alpha هرگز عوض نمی‌شود. `tone_mode::luma` (پیش‌فرض، فقط روشنایی BT.601) یا `per_channel`.
- **معماری** (تصمیم کاربر): `*_inplace` یک template روی نوع عنصر است که در هدر فقط **declaration** دارد (`template <class T> ... (mat<T>&, ...)`) و بدنه و instantiation صریح (`uint8_t`، `float`) آخر `tone.cpp` است. شکل‌های copy و rvalue (`f(const M&)`، `f(M&&)`) در هدر و inline‌اند و روی همان `*_inplace` سوار می‌شوند. منطق مشترک: `tone_kernel<T>` (دو specialization) و `remap_from_histogram<T>` داخل `tone.cpp`. کاربر header-only نخواست چون flag محاسبه (بدون FMA) باید در `tone.cpp` بماند.
- **traits** (`mat.hpp`، `image.hpp`): `stb::traits::is_mat_v`، `mat_value_t`، `is_image_input_v`، و `if_image_t<M, R = M>` / `if_image_rvalue_t` (SFINAE در نوع برگشتی).
- **`include/stb/parallel.hpp`**: `stb::utils::threads_for`، `run_parallel`، `parallel_for` عمومی شدند (قبلاً `src/util/parallel.hpp` و `detail::`). پوشه‌ی `stb/utils/` ساخته نشد (فایل تخت). `src/util/parallel.hpp` فقط hookهای داخلی را دارد.
- **Python**: `ToneMode`، `histogram` (شکل `(C, bins)`)، `equalize`، `auto_contrast`، `match_histogram`، `gamma`، `levels`، `gamma_lut`، `levels_lut`، `apply_lut`، و متدهای `Image` با `inplace=True` (خود شیء را برمی‌گرداند).

## رفع‌ها

- UBSan در کد vendored resize (`coders.inl`، `coefficients.hpp`، `simd_vec.hpp`): `memcpy` به‌جای `int*`/`uint64*`، و `_mm_loadh_pi`/`_mm_storeh_pi` به‌جای `double*`. warning Debug `ring_buffer_size` در `sampler.hpp` هم رفع شد. کل suite C++ زیر ASan+UBSan تمیز است (612 تست).
- **lcov در CI (`font.py:110`، `Atlas.__repr__`)**: coverage.py برای تابعی که هیچ‌وقت صدا زده نشود `DA:<خط def>,1` (def هنگام ساخت کلاس اجرا می‌شود) و `FNDA:0` می‌نویسد و lcov این ناسازگاری را رد می‌کند. ریشه: تستی `repr(atlas)` را صدا نمی‌زد. تست اضافه شد (`test_font.py::test_atlas`). با یک اسکریپت روی خروجی lcov کل suite Python هیچ تابع ناسازگار دیگری پیدا نشد؛ اگر بعداً تابعی بدون تست اضافه شد، همین خطا دوباره می‌آید (راه حل: تست، نه `--ignore-errors`).

## باز

- **خطای Nehalem در CI (`illegal instruction` در job `emulate`، اجرای #162)** روی ساخت من تکرار نشد (qemu-user با `apt-get update && apt-get install qemu-user`؛ `qemu-x86_64 -cpu Nehalem python3 ...` پاس می‌شود). در اجرای #163 که کاربر چسباند فقط job `build-coverage` شکست خورده بود. اگر دوباره دیده شد: لاگ کامل job یا `objdump -d` روی `.so` داخل wheel لازم است (حدس: تابع inline/template که در TU با `target("avx2")` instantiate و weak شده؛ تأیید نشده).
- بقیه‌ی دور ۱: تبدیل رنگ (HSV/HSL/YCbCr)، `pixelize`، `median_filter`، `unsharp_mask`، PSNR/SSIM/MAE. هر کدام **اول API را بنویس و منتظر تأیید بمان**. `checklist.md` هنوز بخش پردازش تصویر ندارد (سؤال بی‌پاسخ).
- `equalize` فرمول کلاسیک cdf_min است (نه فرمول Pillow؛ تا حدود 13 سطح فرق دارد). `auto_contrast` تا یک سطح با Pillow فرق دارد.
- محیط sandbox: `apt-get update` لازم است قبل از نصب بسته؛ بیلد Python با `pip install . --no-build-isolation -Cbuild-dir=/home/claude/build-py` و اجرای foreground با `timeout 280` کار می‌کند (پس‌زمینه با پایان فراخوانی کشته می‌شود). `build-py/` در `.gitignore` نیست: `git add -A` فقط وقتی بی‌خطر است که بیلد خارج از ریپو باشد.

---

# handoff: پردازش تصویر (mat، فیلترها، superpixel) و وضعیت merge، 2026-11-13

**این بخش را اول بخوان؛ زیرش متن قدیمی‌تر handoff (novasvg، فونت، logging، ...) است و هنوز معتبر است.**

## وضعیت ریپو

- شاخه‌ی `master` ریپو `mohammadraziei/libstb`. این بار ریپو public بود: `git clone` و `git fetch origin` کار کرد (کلون عمقِ 1 است، پس `git log` کامل ندارد و `git fetch --unshallow` اگر لازم شد).
- کاربر **merge** می‌خواهد (نه rebase): `git merge origin/master`. آخرین merge (`d106cce`) بدون تداخل بود و تا `84800c9` (v0.4.0) رسید. بعد از merge: C++ **582 تست پاس**، Python **1700 پاس** (تست‌های `test_packaging.py` و `test_cmake_dir_layout` را deselect کردم چون چیدمان بسته‌ی نصب‌شده را می‌سنجند و من بسته را دستی چیدم؛ روی wheel واقعی یا CI اجرا کن).
- کاربر خودش یک بار zip من را commit کرد (`cc73500`، پیام «Fix compilation errors for filters and superpixels»): فایل‌های filters/superpixel دو طرف **یکسان** بودند، پس merge بدون تداخل شد. اگر باز چنین شد، قبل از merge با `git diff HEAD origin/master --stat` ببین واقعاً چه فرق دارد.
- `build/` در `.gitignore` است ولی `build-py/` نه: هرگز `git add -A` نزن؛ فقط مسیرهای مشخص (`include src tests CMakeLists.txt NOTICE.md handoff.md ...`) را add کن، و در zip هر دو را exclude کن (`zip -qr out.zip libstb -x 'libstb/build/*' 'libstb/build-py/*'`).
- `checklist.md` الان **هیچ بخشی درباره‌ی پردازش تصویر ندارد** (بخشی که من نوشتم در commit `2be4b9a` حذف شد؛ عمدی بود یا نه را نمی‌دانم و دوباره اضافه‌اش نکردم). قبل از اضافه کردن دوباره از کاربر بپرس.

## قاعده‌های کاربر (باز هم)

پاسخ فارسی؛ **em dash ممنوع** (در کد، متن، commit، مستندات)؛ فقط **CMake** (نه g++ مستقیم)؛ **قبل از هر API جدید، API را توضیح بده و منتظر تأیید بمان**؛ warning از ریشه رفع شود (نه با pragma یا flag)؛ در پایان هر مرحله **کل پروژه zip و با `present_files` داده شود** (نه patch)؛ هر مرحله بعد از merge از origin شروع شود. کاربر گفت «به صلاح‌دید خودت» وقتی نام یا معماری را به من سپرد (مثل `mat` در برابر `basic_mat`)، ولی هنوز API عمومی جدید را قبلش تأیید می‌کند.

## چه ساخته شد (همه commit شده؛ `c0e405c` و `e4d67bd` و merge ها)

**معماری نوع‌ها** (`include/stb/mat.hpp`، تصمیم کاربر: «کرنل ماتریس است نه تصویر، و تصویر alias باشد»):
- `mat<T>` تنها نوع آرایه است: `width x height` با `channels` دلخواه (≥1)، interleaved، بدون padding، **move-only** با `copy()` صریح، `wrap` بدون کپی با keep-alive. `mat8u`، `mat32f`، `mat32i` aliasهایش هستند. اندیس `(x, y, c)` (ستون اول)، `rows()`/`cols()`، `row(y)`، `fill`. سازنده‌ی `mat32f k = {{1,2,1},{2,4,2},{1,2,1}};` برای کرنل.
- `image8u : public mat8u` (همه‌ی decode/encode/blend/resize/exif/canvas مثل قبل)؛ `using image = image8u;` `using image32f = mat32f;`. `premultiplied_image` جدا ماند و از `detail::image_base` (= `image_base_t<uint8_t>` در `mat.hpp`) ارث می‌برد.
- `pixel_format`، `channel_count`، `pixel_format_from_channels`، `edge_mode` در `mat.hpp` تعریف شده‌اند (از `image.hpp` منتقل شدند). `mat::format()` برای بیش از 4 کانال `invalid_argument` می‌دهد.
- تبدیل نوع پیکسل: `cast<To>(src)` (حافظ بازه: سفید، سفید می‌ماند): `cast<float>(mat8u)` مقدار / 255 با تقسیم واقعی، `cast<std::uint8_t>(mat32f)` round(clamp(v,0,1)*255) و NaN صفر، و هم‌نوع یک کپی؛ برای هر جفت نوع صحیح و float کار می‌کند (`value / max`)؛ متد `Image::cast<To>()` هم هست؛ در `src/image/math_ops.cpp`.
- `edge_mode { clamp, reflect (dcba|abcd|dcba), mirror (dcb|abcd|cba)، wrap, zero }`. جدا از `resize_edge` (آن enum مال stbir است و معنایش یکی نیست؛ alias نشد).

**لایه‌ی عددی داخلی** (`src/image/math_kernels.hpp` + `math_ops.cpp` + `math_scalar.cpp`): کرنل‌های سطری (`u8_to_f32`، `f32_to_u8`، `fir_h`، `fir_v`، `add`، `magnitude`) یک بار به‌صورت always-inline نوشته شده و سه بار instantiate می‌شوند (AVX2 با target attribute، baseline، scalar با auto-vectorize خاموش)؛ انتخاب با `detail::math()` از `current_backend()` (همان `set_simd`/`simd_scope`). هر مقدار خروجی با ترتیب ثابت و **بدون FMA و بدون reduction افقی** حساب می‌شود (CMake: `-ffp-contract=off;-fno-math-errno` روی این فایل‌ها)، پس همه‌ی backendها و هر تعداد thread **بیت‌به‌بیت یکی** هستند (تست دارد). نکته: `current_backend()` thread-local است؛ کرنل را در thread صدازننده بگیر و به workerها بده (کد همین‌طور است).

**فیلترها** (`include/stb/filter.hpp`، `src/image/filter.cpp`): `convolve` (کرنل دوبعدی مستقیم؛ یا جداشدنی `row_kernel, col_kernel`)، `gaussian_kernel(sigma, radius=0)` (1xN، radius صفر = ceil(3σ))، `gaussian_blur`، `box_blur` (running sum به double، O(1) در شعاع؛ ورودی 8 بیتی از یک کپی float می‌گذرد)، `sobel` (kernel `{-1,0,1}` x `{1,2,1}`، بدون normalize: پله‌ی ارتفاع 1 می‌شود 4) و `magnitude(gradients)`. روی `mat8u` (خروجی `image8u`) و `mat32f` (خروجی `mat32f`) overload دارند. `convolve` **correlation** است (kernel flip نمی‌شود، مثل `filter2D`)، پهنا و ارتفاع کرنل باید فرد باشد. ورودی 8 بیتی بدون کپی float کامل (آداپترهای `u8_in/u8_out` سطر به سطر) پردازش می‌شود؛ بخش افقی یک تصویر float میانی می‌سازد (تنها temporary). ثابت‌های `tap_ns`/`copy_ns`/`box_ns` برای `parallel_for` **حدسی و پایین‌اند** (اندازه‌گیری نشده).

**superpixel** (`include/stb/superpixel.hpp`، `src/image/superpixel.cpp`، `src/image/lab.hpp`): `superpixel_method { slic, slico (پیش‌فرض), snic }`، `superpixel_options {count=400, compactness=10, iterations=10, enforce_connectivity=true, method}`، `region_map` (در `stb/region_map.hpp`، نام قبلی `superpixel_map` الان alias است؛ move-only، `labels()` یک `mat32i`، `region_of(x,y)`، `count()`، `mean_colors(src)`، `stats()` که `component_stat` می‌دهد، `mask(r)`، (رسم فقط با `canvas::add_regions(map)` است: `borders(width, color)`، `fill_mean()`، `fill_colorize(palette)`؛ `borders()`/`region_borders`/`mean_color`/`colorize` از API عمومی حذف شدند و فقط canvas از `border_layer`/`mean_picture`/`colorize_picture`ِ private استفاده می‌کند)، `copy()`)، `superpixels(const mat8u&, options)`. از روی مقاله‌ها نوشته شد (**هیچ کدی کپی نشده**؛ کد superpixels-revisited/OpenCV/SLIC رسمی GPL یا غیرتجاری‌اند). SLIC/SLICO: assignment به‌شکل gather روی مراکز bucket شده (موازی)، مجموع مراکز با fixed-point 16.16 تا ترتیب جمع و تعداد thread اثری نگذارد؛ SNIC: heap ترتیب‌دار (یک thread). اتصال: BFS بر قطعه‌ها و merge قطعه‌های کوچک (< S²/4) به همسایه با بیشترین مرز مشترک. ورودی gray/gray_alpha/rgb/rgba (alpha نادیده). نتیجه روی هر thread count یکی است (تست). `NOTICE.md` مقاله‌ها را ثبت کرده و می‌گوید وضعیت پتنت بررسی نشده.

**Python** (`src/bindings/python/bind_filter.cpp`، ثبت در `binding.cpp/.hpp` و `libstb/__init__.py`): `EdgeMode`، `SuperpixelMethod`، `SuperpixelMap` (`labels` یک view read-only int32 که map را زنده نگه می‌دارد)، توابع `gaussian_blur`، `box_blur`، `convolve` (2D یا row+col)، `gaussian_kernel`، `sobel` (tuple `(dx, dy)`)، `magnitude`، `superpixels`، `cast(x, type)` (type: یکی از `"uint8"`، `"uint16"`، `"uint32"`، `"int16"`، `"int32"`، `"float32"`، `"float64"` یا dtype نامپای)، و همان‌ها به‌صورت متد روی `Image`. ورودی `Image` یا آرایه‌ی float32 با شکل (H,W) یا (H,W,C) (خروجی همان شکل). `edge` فقط keyword (`edge="mirror"` یا `EdgeMode.MIRROR`). کرنل می‌تواند لیست تودرتو، آرایه‌ی float64 یا float32 باشد. GIL آزاد می‌شود. تست: `tests/python/test_filter.py` (مقایسه با numpy و SciPy اگر نصب باشد)، `test_superpixel.py`.

**تست C++:** `tests/cpp/test_mat.cpp`، `test_filter.cpp`، `test_superpixel.cpp`. (تست قدیمی `test_image_types.cpp` حذف شد.)

**سنجش دستی** (512x512 RGB، **یک هسته**): SNIC حدود 97 ms، SLIC 136 ms، SLICO 124 ms، gaussian σ=3 حدود 8 ms، sobel+magnitude حدود 9 ms. کیفیت را روی `astronaut.png` با چشم دیدم (مرزها روی لبه‌ها). **هیچ بنچمارکی در برابر OpenCV/Pillow/scikit-image اجرا نشده** و ماشین چندهسته‌ای نبود: ثابت‌های cost و آستانه‌ی thread تنظیم نشده‌اند.

## محیط build در sandbox (چیزی که وقت می‌گیرد)

`pip install cmake ninja nanobind scikit-build-core numpy pytest pillow scipy --break-system-packages` (cmake از PyPI، 4.x). فقط یک هسته است و هر فراخوانی bash حدود 300 ثانیه؛ build را پس‌زمینه بگیر: `setsid nohup cmake --build build --target test_stb_cpp > /tmp/log 2>&1 < /dev/null &` و با `sleep` پیگیری کن (بدون `setsid` با پایان فراخوانی کشته می‌شود). بیلد اول حدود 8 دقیقه، تغییر هدر `image.hpp` یا `mat.hpp` کل پروژه را دوباره می‌سازد.
- C++: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTB_BUILD_PYTHON=OFF` سپس `cmake --build build --target test_stb_cpp` و `cmake --build build --target stb_test_cpp` (اجرا، خروجی را به فایل بریز و فقط `FAILED|PASSED|test cases ran` را grep کن؛ اسم تست‌ها کلمه‌ی «error» دارند).
- کتابخانه‌ی مشترک: `--target stb_core` (تست‌ها منبع را خودشان کامپایل می‌کنند، پس `build/libstb.so` را جدا بساز اگر برنامه‌ی دیگر لینک می‌کنی).
- Python: `cmake -S . -B build-py -G Ninja -DCMAKE_BUILD_TYPE=Release -DSKBUILD=ON -Dnanobind_DIR=$(python3 -m nanobind --cmake_dir)` سپس `--target libstb_py`. بسته را دستی بچین: پوشه‌ی `src/bindings/python/libstb/` + `libstb_py.abi3.so` از `build-py/src/bindings/python/` در یک پوشه (مثلاً `/tmp/pkg/libstb/`)، بعد `PYTHONPATH=/tmp/pkg LD_LIBRARY_PATH=$PWD/build-py LIBSTB_NO_MEMRAY=1 python3 -m pytest tests/python -q`. `test_packaging.py` و `test_cmake_dir_layout` فقط روی نصب واقعی کار می‌کنند.
- دام‌ها که این دور خوردم: `std::vector<double> w(std::size_t(n));` یعنی **most vexing parse** (تابع اعلام می‌شود): از `static_cast<std::size_t>(n)` استفاده کن؛ در یک `python3` با `str.index` برای برش متن، anchor باید در محدوده‌ای که می‌خواهی جست‌وجو شود شروع شود (یک بار متنی که خودم در بخش دیگر هدر کپی کرده بودم را اشتباه چید و کل کلاس را پاک کرد؛ با `git checkout` برگشت).

## کارهای بعدی (به ترتیبی که با کاربر توافق شد)

دور ۱ (از لیست): هیستوگرام، `equalize` (روشنایی در YCbCr/LAB تا رنگ‌ها جابه‌جا نشوند، `per_channel` اختیاری)، `match_histogram`، `auto_contrast`، gamma/levels/LUT، تبدیل‌های رنگ (CIELAB موجود است در `lab.hpp` ولی داخلی، HSV/HSL/YCbCr)، `pixelize` (+ `mean_color` برای موزائیک هوشمند)، `median_filter`، `unsharp_mask`، و معیارهای PSNR/SSIM/MAE. دور ۲: `bilateral_filter`، `guided_filter`، Scharr، **Canny**، آستانه‌گذاری (Otsu، تطبیقی)، morphology (`mat8u` به‌عنوان structuring element)، connected components (الان داخل superpixel است و باید عمومی/مشترک شود)، `warp_affine/perspective`، CLAHE. دور ۳: دیترینگ و پالت، QOI/GIF، ردیابی مرز به `stb::outline`، QR. WebP جدا و آخر (حدسی 200 تا 400 KB، شاید اختیاری). DISF/SICLE فقط بعد از بررسی لایسنس/پتنت.
- هر کدام **API پیشنهادی را اول بنویس و منتظر تأیید بمان**.
- اندازه‌ی wheel: الان حدود 600 تا 700 KB (گفته‌ی کاربر)؛ حدس من برای همه‌ی دورها بدون WebP +180 تا +340 KB است و **اندازه‌گیری نشده** (بعد از هر دور با `size`/`bloaty` بسنج).
- جایگزین کردن حلقه‌های ساده‌ی reduction: PSNR/SSIM/dot به کرنل‌های کاهش با ترتیب ثابت (8 lane ثابت، بلوک‌های ثابت، جمع جزئی‌ها به ترتیب) نیاز دارند تا بیت‌به‌بیت یکی بمانند؛ هنوز ساخته نشده‌اند.
- بهینه‌سازی‌های ممکن (هیچ‌کدام اندازه‌گیری نشده): fuse کردن دو پاس افقی/عمودی در نوار سطری (الان یک تصویر float میانی)، مسیر 16 بیتی ثابت‌نقطه برای blur روی 8 بیت، `box_blur` مستقیم روی 8 بیت، بهتر کردن SNIC (heap بزرگ: حافظه حدود 12 بایت به‌ازای هر ورودی heap، تا ~4N ورودی).

## سؤال‌های باز برای کاربر

- `to_8u` و `to_f32` حذف شدند (بدون alias) و جایشان `cast<To>` است: در C++ `stb::cast<float>(x)` و `img.cast<float>()`، در Python `stb.cast(x, "float32")` و `img.cast("float32")`. نتیجه‌ی Image به uint8 یک Image است، بقیه‌ی نتیجه‌ها آرایه‌اند.
- `mat` copy ندارد (move-only)؛ اگر برای کرنل‌های کوچک بد بود، copyable کردنش تغییر کوچک است ولی با رفتار تصویر ناهماهنگ می‌شود.
- کلاس‌های Python برای `mat32f` ساخته نشد (آرایه‌ی numpy مستقیم استفاده می‌شود)؛ اگر کاربر `Mat32F` خواست، نام را با هم تعیین کنید.
- `docs/guide.md`، `README.md`، `CHANGELOG.md` هنوز درباره‌ی `mat`/filters/superpixel چیزی ندارند و مثال (`examples/`) هم ندارد؛ و `checklist.md` پیشرفت را نشان نمی‌دهد. قبل از انتشار اضافه شود.
- ویندوز/MSVC/macOS/ARM اجرا نشده؛ `-ffp-contract=off` برای MSVC در CMake نیست (فقط GNU/Clang).

---

# وضعیت: issue های ۱۰ و ۱۱ novasvg و سه قابلیت بعدی (کار روی `af2c386`، commit نشده)

issue 10 (weight/width/legacy_family_name) و 11 (`composite_row` + SIMD) قبلاً commit شدن. اضافه شد: `premultiplied_image::fill` و
`into_image() &&` (ops.cpp)، `stb::span_set` (`raster.hpp`، `src/draw/span_set.cpp`)، `base64_*` (`util.hpp`، `src/util/base64.cpp`)، تست‌ها
(`test_premultiply.cpp`، `test_span_set.cpp`، `test_base64.cpp`)، CHANGELOG و `docs/guide.md`. دیگه issue برای novasvg نمی‌نویسیم:
هر چیز عمومی که کم باشه مستقیم همین‌جا پیاده می‌شه و novasvg بهش سوییچ می‌کنه. gate: ۵۴۰ تست C++، ۱۶۷۱ تست Python، بدون warning.
در ویندوز به جای `std::min/max` از `STB_MIN/STB_MAX` استفاده کن، و به جای `std::numeric_limits<T>::max()` از `(std::numeric_limits<T>::max)()` (ماکروهای `windows.h`؛ CI نسخه‌ی 0.4.0 روی `test_filter.cpp` و `test_mat.cpp` همین‌طور شکست و درست شد).

# handoff.md (وضعیت پروژه برای ادامه‌ی کار در چت بعدی)

تاریخ: 2026-11-11 (جدیدترین بخش: «2026-11-11» آخر فایل؛ تاریخ بالا مربوط به متن قدیمی‌تر است) (جدیدترین وضعیت: بخش «وضعیت فعلی» پایین؛ ادامه‌ی متن از 2026-11-09 است) (بعد از 2026-11-06: GPOS برای kerning و mark، `glyph_kind`، `shape` با بازه، ترتیب marks؛ بخش 9 پایین). ریپو: mohammadraziei/libstb، شاخه‌ی `master`، آخرین commit محلی `0e84241` (`v0.9.0-8`، هشت commit بعد از 0.9.0).
این فایل untracked است (قبل از push حذفش کن). **تغییرات بخش «کارهای commit نشده» پایین هنوز commit نشده‌اند**
(working tree عمداً dirty است: حدود 90 مسیر در `git status`).

## قاعده‌های کاربر (حتماً رعایت شود)

- پاسخ‌ها فارسی. در پایان هر کار **کل پروژه zip شود** (نه patch/diff) و با `present_files` داده شود.
- **em dash (U+2014) ممنوع** (در کد، متن، مستندات، کامنت). به‌جایش دونقطه، ویرگول، پرانتز یا خط تیره‌ی ساده `-`.
- فقط با **CMake** build و تست شود، هیچ‌وقت g++ مستقیم.
- **قبل از پیاده‌سازی هر API جدید، API پیشنهادی را توضیح بده و منتظر تأیید بمان** (این بار هم برای logging همین شد).
- در API عمومی `std::shared_ptr` / `std::make_shared` نباید دیده شود (مالکیت را داخل شیء پنهان کن).
- کاربر این‌ها را **نخواست**: `stb::format` ({}-style؛ `sformat` کافی است) و کلاس `stb::file::path` (`std::filesystem::path` کافی است).
- ویندوز: `<windows.h>` ماکروهای `near`، `far`، `small`، `min`، `max` دارد؛ این‌ها را اسم تابع یا متغیر نگذار.

## وضعیت فعلی (2026-11-10، آخرین دور: این بخش را اول بخوان)

**ریپو و تحویل.** ریپو `mohammadraziei/libstb` برای من private بود (codeload 404، API 403): نتوانستم pull بگیرم، پس همه‌ی کار روی zipهایی است که کاربر داده. zip فاقد `.git` است. اگر روی ریپو چیزی عوض شده، کاربر باید zip تازه بدهد. کارهای این دور commit نشده‌اند (zip کل پروژه در `libstb.zip` تحویل شد).

**وضعیت issueهای novasvg** (`libstb-issues.md` و `libstb-issues (2).md`):

| # | موضوع | وضعیت |
|---|---|---|
| 1 | Porter-Duff و `blend_mode::exclusion` | انجام شده |
| 2 | رنگ CSS در `stb::color` | انجام شده |
| 3 | `matrix::map_rect` و `map` آرایه‌ای | انجام شده |
| 4 | `outline::arc_to` | انجام شده؛ `outline::from_svg_path` (اختیاری) ساخته نشده |
| 5 | `outline::tight_bounds` | انجام شده |
| 6 | `family_name`/`is_bold`/`is_italic`/`font::scan`/`system_fonts` | انجام شده (2026-11-11، commit نشده) |
| 7 | گرد کردن hsl روی .5 | قبلاً رفع شده |
| 8 | شکل‌دهی متن LTR (GSUB/GPOS) | انجام شده این دور |
| 9 | نوع premultiplied ARGB32 | انجام شده این دور (گزینه ۲: نوع جدا) |

**کارهای این دور** (جزئیات در سه بخش `2026-11-10` آخر همین فایل): (الف) `image::premultiplied()` و `unpremultiplied()`؛ (ب) `premultiplied_image` روی پایه‌ی مشترک `detail::image_base`، با bind پایتونِ `PremultipliedImage`؛ (ج) شکل‌دهی متن LTR در `font::shape` (و درنتیجه `draw_text`، `measure`، `render`).

**نتیجه‌ی تست آخر** (CMake، gcc، لینوکس، `-j2`): C++ 500 تست پاس، صفر warning؛ پایتون 1672 پاس و 4 skip (uharfbuzz نصب بود و مقایسه‌ها با HarfBuzz اجرا شدند). ویندوز (MSVC)، macOS و ARM اجرا نشده‌اند.

**کار بعدی: issue 6.** API جدید است: اول پیشنهاد API را بنویس و منتظر تأیید بمان (قاعده‌ی کاربر). پیشنهاد اولیه از خود issue: `std::string font::family_name() const` (UTF-8، name id 1 و ترجیحاً 16)، `bool is_bold() const`، `bool is_italic() const` (OS/2 `fsSelection`، fallback `head.macStyle`) و `static std::vector<font_face_info> font::scan(path)` با `{index, family_name, bold, italic}` برای هر face بدون parse کامل فایل؛ `font::system_fonts()` اختیاری و تصمیم کاربر. معیار: DejaVu Sans، DejaVu Sans Bold و یک face ایتالیک درست گزارش شوند و `.ttc` به‌ازای هر face یک ورودی بدهد. فونت‌های DejaVu در sandbox در `/usr/share/fonts/truetype/dejavu/` هستند، ولی `data/fonts` فقط Vazirmatn دارد: برای تست commit‌شده یک فونت مصنوعی با fontTools بساز (مثل `tests/data/make_latin_test_font.py`).

**کارهای مانده و سؤال‌های باز برای کاربر**
- سؤال: اسم پایه‌ی مشترک را `detail::image_base` گذاشتم (کاربر `stb::_image_base` پیشنهاد داده بود). تغییرش یک rename است.
- سؤال/بررسی: قاعده‌ی «`std::shared_ptr` در API عمومی دیده نشود» بالا هست، ولی `premultiplied_image::wrap(..., std::shared_ptr<void> keep_alive)` هم‌شکل `image::wrap` است و `image_base` عضو protected از نوع `shared_ptr` دارد (قبلاً private در `image` بود). اگر کاربر آن قاعده را سخت می‌خواهد، باید `keep_alive` عوض شود (مثلاً یک deleter یا `std::function<void()>`). از کاربر بپرس.
- `PremultipliedImage.__array_interface__` را خودم به پایتون اضافه کردم (نمای uint32 بدون کپی)؛ اگر نخواست حذف شود. `wrap` در پایتون bind نشده (به GC و keep-alive نیاز دارد).
- **تغییر قابل‌مشاهده:** `draw_text`/`measure`/`render` حالا ligatureهای `liga` فونت را نشان می‌دهند (مثلاً "fi"). راهی برای خاموش کردنش در `draw_options` نیست (فقط `shape_options::ligatures`). اگر goldenهای novasvg به‌هم خورد، شاید گزینه‌ی جدید لازم شود (API جدید: اول پیشنهاد).
- شکل‌دهی لاتین داخل خط RTL و normalize کردن نویسه‌ها (`e` + U+0301 ← `é`) انجام نشده؛ issue 8 فقط متن LTR را خواسته بود.
- بنچمارک premultiply را قبل و بعد از refactor کرنل کنار هم اجرا نکردم (فقط یک اجرا بعد از تغییر، بدون افت واضح).
- بعد از merge: انتشار نسخه (CHANGELOG در Unreleased است)، پاسخ در novasvg و حذف کدهای تکراری آن (`blend`، `color_parse`، `matrix` helperها، `bounding_rect`، `surface`/`pixmap`، و بعد از issue 6 خواننده‌ی sfnt).

**محیط build در sandbox** (چیزهایی که زمان تلف می‌کنند): هر دستور حداکثر 300 ثانیه است و فقط یک هسته هست؛ `cmake`، `nanobind`، `numpy`، `pillow`، `pytest`، `scikit-build-core` و `uharfbuzz` را با `pip install --break-system-packages` نصب کن (cmake از PyPI در `/usr/local/bin`). configure: `cmake -S . -B /tmp/b -DCMAKE_BUILD_TYPE=Release`. build کامل حدود 4 دقیقه است: آن را پس‌زمینه بگیر (`setsid nohup sh -c 'cmake --build /tmp/b -j2 > /tmp/build.log 2>&1; echo $? > /tmp/build.done' ... &`) و با `sleep` پیگیری کن، وگرنه با پایان دستور ساخت می‌میرد. تست C++: `/tmp/b/tests/cpp/test_stb_cpp`؛ تست پایتون: `cd /tmp/b/python/install && python3 -m pytest /مسیر/tests/python -p no:cacheprovider -q`. مقایسه با HarfBuzz روی متن تک‌اسکریپتی: `buf.cluster_level = MONOTONE_CHARACTERS` بگذار و متن را با اسکریپت واحد بده (HarfBuzz کل بافر را با اسکریپت اولین حرف می‌سازد).

## کارهای commit نشده (به ترتیب پیشنهادی commit)

**به‌روزرسانی (آخرین دور):** کارهای شماره‌دار پایین (بازنامگذاری، logging، shape، WOFF1، API فونت پایتون، `to_pil`) بین‌راه در تاریخچه‌ی git commit شده‌اند؛
فقط «این دور» (بخش بعدی: `data/`، مثال‌ها، تست‌ها، اصلاح leak) commit نشده است.

همه با CMake بیلد و تست شده‌اند (gcc، لینوکس، `-j2`): C++ 442 تست پاس (از جمله `font::shape`، `logging_os` و 17 تست `test_sample_data.cpp`)، `ctest` کامل پاس، صفر warning،
پایتون 1624 پاس و 4 skip (torch نصب نبود؛ uharfbuzz نصب بود و تست‌های مقایسه با HarfBuzz اجرا شدند). ویندوز، macOS و Android هنوز اجرا نشده‌اند.

1. **بازنامگذاری** (فقط نام، بدون تغییر رفتار):
   - هندسه‌ی برداری `stb::path` شد `stb::outline` (`include/stb/outline.hpp`، `src/draw/outline.cpp`) با `outline_op`،
     `outline_command`، `outline_item`، `canvas::add_outline`. پایتون: `Outline`، `CanvasOutline`، `Image.fill_outline` و
     `stroke_outline`، `Canvas.add_outline`. نوع داخلی rasterizer شد `detail::fixed_outline`
     (`src/draw/raster/fixed_outline.hpp`). این نام‌ها فقط در Unreleased بودند.
   - `include/stb/shaping.hpp` شد `include/stb/rtl.hpp` (و `src/font/shaping.cpp` شد `rtl.cpp`). **یک شکست API نسبت به 0.9.0**
     (فقط نام هدر؛ `stb.h` همان را include می‌کند).
   - ساختار فایل: انکودرها و deflate رفتند `src/codec/encode/`؛ `src/font/truetype/raster.cpp` شد `glyph_raster.cpp`؛
     `bind_raster.cpp` شد `bind_outline.cpp`؛ `src/image/resize/simd.hpp` شد `simd_vec.hpp`.
   - **عمداً دست نخورد:** `stb::shape`، `draw_shape`، `shape_item`، پایتون `CanvasShape` (API منتشرشده). اگر کاربر خواست عوض شود،
     پیشنهاد قبلی `draw_primitive` بود. `include/stb/export.hpp` (دارای `STB_MIN/STB_MAX`) هم جابه‌جا نشد.
2. **اصلاح CI ویندوز:** در `tests/cpp/test_font_outline.cpp` تابع `near` شد `close_to`؛ در `examples/cpp/tour.cpp` متغیر `small`
   شد `tiny`. **روی CI ویندوز هنوز اجرا نشده**؛ بعد از push لاگ را بررسی کن (در لاگ قبلی فقط همان یک خطای C2062 بود؛
   بقیه warning بودند: C4244 در `bidi.cpp`، C4996 برای `fopen`/`getenv`).
3. **`stb::logging`** (جدید، کامل در C++): `include/stb/logging.hpp` + `src/util/logging.cpp` + `tests/cpp/test_logging.cpp` (19 تست).
   - مدل Python `logging`: `get_logger("libstb.simd")` با سلسله‌ی نقطه‌ای، `logger` (سطح مؤثر از جدّ، `propagate`، printf-style
     `debug/info/warning/error/critical/log/vlog` روی `sformat`)، `handler` (`stream_handler`، `file_handler`، `callback_handler`،
     `null_handler` یا کلاس دلخواه با override کردن `emit`)، `formatter` (الگوی Python: `%(asctime)s [%(levelname)-8s] %(name)s: %(message)s`)،
     `basic_config`. سطح‌ها همان عددهای Python (10 تا 50) و `notset`.
   - `logger::add_handler(H)` handler را **by value** می‌گیرد و `H&` برمی‌گرداند (shared_ptr فقط داخل است)؛ `remove_handler(h)`.
   - registry داخل `.cpp` است (نه header، چون کتابخانه shared است) و هرگز نابود نمی‌شود. logging هیچ‌وقت exception نمی‌دهد.
   - «last resort» مثل Python: اگر هیچ handler در سلسله نباشد، warning به بالا روی stderr می‌رود به‌شکل `<logger>: <message>`.
   - `LIBSTB_LOG=debug|info|warning|error|critical|<عدد>` سطح logger `libstb` را تنظیم می‌کند.
   - دو هشدار قبلی stderr (`LIBSTB_SIMD`، `LIBSTB_THREADS`) حالا از `libstb.simd` و `libstb.threads` رد می‌شوند. **تغییر خروجی:** پیشوند
     قبلی `libstb: ` شد `libstb.threads: ` / `libstb.simd: `.
   - از aixlog (https://github.com/badaix/aixlog، v1.5.0، MIT) فقط **ایده** گرفته شد (مفهوم sink، sinkهای پلتفرمی)؛ **هیچ کدی کپی نشده**،
     پس `NOTICE.md` دست نخورده. aixlog را در `/tmp/aixlog` clone کرده بودم (موقت است؛ دوباره clone کن).
   - مستندات: `docs/guide.md` (بخش Logging)، `CHANGELOG.md` (Added و Changed در Unreleased)، `checklist.md`.

4. **پل پایتون برای logging** (تمام شد، commit نشده): `src/bindings/python/bind_logging.cpp` + `tests/python/test_logging.py` (15 تست).
   با `import libstb` خودکار نصب می‌شود (تأیید کاربر)؛ یک `callback_handler` روی `libstb` که رکورد را با GIL به
   `logging.getLogger(name).log(levelno, message)` می‌دهد. سطح C++ روی `debug` باز می‌شود مگر `LIBSTB_LOG` تنظیم باشد. تنها تابع عمومی:
   `libstb.logging_bridge(enabled)`؛ `libstb_py._log(name, level, msg)` خصوصی و فقط برای تست است. `Py_IsFinalizing` در stable ABI نیست
   (فقط `Py_IsInitialized`). **نکته:** اگر روزی thread کارگر libstb log کند، callback روی GIL منتظر می‌ماند و ممکن است با thread صدازننده‌ای که
   GIL را نگه داشته و join می‌کند deadlock شود؛ الان فقط دو هشدار env روی thread صدازننده log می‌شوند.

5. **logging خود کتابخانه + ADRها** (تمام شد، commit نشد): `src/util/log.hpp` (loggerهای `libstb.decode|encode|resize|zlib|font|raster|simd|threads`)
   و فراخوانی‌ها در `image.cpp` (decode/encode)، `resize.cpp`، `simd.cpp`، `threads.cpp`، `zlib.cpp`، `font.cpp` (glyph گمشده)،
   `draw/raster.cpp` و `draw/raster/dash.cpp` (هشدارها). سیاست در `docs/adr/0003-logging-policy.md`: DEBUG یعنی «چه تصمیمی گرفتم»،
   WARNING فقط وقتی از درخواست منحرف شدم، بدون INFO/ERROR، هیچ log از thread کارگر `parallel.hpp` (خطر deadlock روی GIL)،
   خطا فقط exception است. هزینه‌ی پل: حدود 0.6 میکروثانیه به‌ازای هر فراخوانی log‌شده (پل loggerهای پایتون را cache می‌کند و قبل از ساختن رشته‌ها `isEnabledFor` می‌پرسد؛ قبلاً 2.5 تا 5 بود؛ اندازه‌گیری در ADR-0002؛ سطح C++ عمداً همیشه DEBUG می‌ماند چون پایتون hook برای setLevel ندارد). تست‌ها:
   `tests/cpp/test_library_logging.cpp` (6) و سه تست در `tests/python/test_logging.py`. ADRها: `docs/adr/0001..0003`
   (0001 بعد از کد و از روی طراحی موجود نوشته شد). نکته: `to_cubic_commands` مختصات NaN را پیش از `make_outline` دور می‌ریزد، پس
   هشدار مختصات ورودی آنجاست و هشدار `make_outline` فقط برای ماتریس NaN است. باگ MSVC در `test_logging.cpp` (`each` در lambda) هم اصلاح شد.

6. **CI ویندوز و warningها** (تمام شد، commit نشد): تست `test_file_handler...` روی ویندوز fail بود چون `file_handler` در حالت text می‌نویسد (CRLF، مثل `FileHandler` پایتون) ولی `slurp` باینری می‌خواند؛ `slurp` حالا text می‌خواند. warningها از ریشه درست شدند، نه خاموش: `stroke_style::dashes{}`، `int(cl.x - x)` در gray_raster، تبدیل صریح `level_` در bidi، `if constexpr ... else` به‌جای کد بعد از `return` در `composite_row`، تغییر نام `code` محلی در jpeg، و در تست‌ها `ofstream`/`stb::env`/`tmpfile_s` به‌جای fopen/getenv/tmpfile. تست‌هایی که عمداً ورودی بد می‌دهند حالا هشدار libstb را با `testutil::log_capture` می‌گیرند و می‌شمارند (خروجی تست ساکت است). بیلد تمیز gcc: صفر warning. ویندوز را نتوانستم اجرا کنم.

7. **WOFF1** (تمام شد، commit نشد): `src/font/woff.hpp` و `woff.cpp` (`detail::woff1_to_sfnt`، `web_font_signature`)، اتصال در
   `src/font/font.cpp` (`unpack_web_font` در `from_memory` و `open`؛ `font_bytes::own` اگر mapping داشته باشد اول `munmap` می‌کند؛
   `face_count` برای `wOFF` ۱ می‌دهد و برای `wOF2` پیام «WOFF2 fonts are not supported»). فقط تشخیص خودکار، بدون تابع عمومی جدید
   (API را کاربر تأیید کرد). تصمیم‌ها: `totalSfntSize` و بلوک‌های metadata/private استفاده نمی‌شوند (اندازه‌ی sfnt از خود جدول‌ها
   حساب می‌شود)؛ `length` باید برابر اندازه‌ی فایل باشد؛ `reserved` چک نمی‌شود؛ ترتیب داده‌ی جدول‌ها در فایل مهم نیست ولی هم‌پوشانی و
   تگ ناصعودی رد می‌شود؛ سقف ۵۱۲ MiB (`limit_error`) و حافظه فقط به اندازه‌ی داده‌ی واقعاً تولیدشده رزرو می‌شود. تست:
   `tests/cpp/test_woff.cpp` (۱۵ تست) و ۲ تست در `tests/python/test_font.py`؛ فونت‌های `tests/data/*.woff` را
   `tests/data/make_woff_test_fonts.py` می‌سازد (از fontTools). تغییر عمومی: کامنت‌های `include/stb/font.hpp`، `docs/guide.md`، `CHANGELOG.md`.
8. **اصلاح CI ویندوز ARM (wheel):** سه تست `tests/python/test_logging.py` مستقیم `import numpy` می‌کردند و روی runner بدون numpy fail
   شدند؛ حالا `pytest.importorskip("numpy")` داخل همان سه تست است (نه سطح ماژول، تا بقیه‌ی تست‌های logging اجرا شوند).

9. **GPOS، `glyph_kind`، `shape(text, begin, end)`** (تمام شد، commit نشده؛ سه issue که کاربر پیشنهاد داد + دو issue بعدی). همه با CMake بیلد و تست شد
   (gcc، لینوکس): C++ 453 تست پاس، `ctest` سه از سه، صفر warning. ویندوز/macOS/MSVC اجرا نشده.
   - **موتور GPOS** (`src/font/shaper/gpos.hpp`، `gpos.cpp`؛ کلاس `otl::positioner`، جای `mark_positioner` که در همین دور ساخته و عوض شد). بعد از GSUB و
     روی glyphها به **ترتیب منطقی** (مثل HarfBuzz) اجرا می‌شود. featureها: `kern`، `dist`، `mark`، `mkmk`، `abvm`، `blwm` برای اولین اسکریپت
     موجود از `arab` و `DFLT` (زبان پیش‌فرض)، lookupها به ترتیب شماره‌ی lookup. نوع‌ها: 1 (single)، 2 (pair، قالب 1 و 2)، 4، 5، 6 (mark به base،
     ligature، mark)، 7 و 8 (context و chaining، هر سه قالب)، 9 (extension). **نوع 3 (cursive) و device/variation tables خوانده نمی‌شوند.**
     گزینش lookup بر اساس feature است؛ قبلاً `face.cpp` همه‌ی lookupهای نوع 2 را اسکن می‌کرد (برای لاتین هنوز همین است، بخش «باز» پایین).
     امنیت: همه‌ی خواندن‌ها range-check، سقف lookup (1024)، subtable (16384)، عمق تو در تو (8)، گلیف در rule (255) و بودجه‌ی تلاش
     (4096 به‌ازای هر glyph، حداکثر 2^26).
   - خروجی در `glyph_record` / `visual_glyph`: `attached`، `mark_x`، `mark_y` (مختصات mark از origin پایه، واحد فونت، y رو به بالا؛ زنجیره‌ی mark-to-mark جمع می‌شود)،
     `kern` (به advance همان glyph اضافه می‌شود)، `shift_x`، `shift_y` (جابه‌جایی رسم)، و در `visual_glyph` فلگ `kerned`: glyph عربی در خطی که فونت
     برایش lookup `kern`/`dist` دارد؛ جفت دو glyph `kerned` دوباره با `face.glyph_kerning` kern نمی‌شود (جلوگیری از اعمال دوباره).
     `arabic_layout::gpos` (`marks` قبلی) مستقل از GSUB ساخته می‌شود (فونت بدون GSUB ولی با GPOS هم کار می‌کند).
   - `font::shape` و `do_layout` (برای `draw_text`) **از یک خروجی** استفاده می‌کنند، پس marks در هر دو یکی است (فقط گرد شدن پیکسل در `draw_text`).
     mark بدون anchor همان قاعده‌ی قدیمی (وسط‌چین روی ink) را می‌گیرد. `kerning=none` فقط `kern` را حذف می‌کند، نه mark را.
   - **ترتیب marks:** `shadda_first` شد `order_marks` (مرتب‌سازی پایدار با combining class، شدّه اول؛ `mark_order` در `text_shaper.cpp`)، هم قبل از GPOS هم
     بعد از bidi. **mark بدون حرف** (بعد از فاصله یا اول متن) حالا advance صفر می‌گیرد (مثل HarfBuzz).
   - **`glyph_kind`** (`normal`، `notdef`، `line_break`) در `shaped_glyph::kind`؛ پایتون: عنصر ششم تاپل C++ ← `ShapedGlyph.kind` (رشته، پیش‌فرض `"normal"`).
   - **`font::shape(utf8, begin, end, options)`:** کل متن شکل می‌گیرد و فقط glyphهایی که cluster‌شان در `[begin, end)` است برمی‌گردند؛ `cluster` همچنان
     آفست در کل متن؛ لبه‌ی وسط UTF-8 یا بازه‌ی بد `invalid_argument`. هزینه: هر فراخوانی کل متن را شکل می‌دهد. پایتون: `Font.shape(..., begin=0, end=None)` (بایت).
   - **امضای API این دور:** `kind` (گزینه‌ی الف: enum) و بازه (امضای `begin, end`) را خودم انتخاب کردم چون کاربر گفت «به صلاح‌دید خودت»؛ کاربر رد نکرد.
   - **تست‌ها:** `tests/cpp/test_font_shape.cpp` (11 تست جدید: `kind`، GPOS mark به base/ligature/mark، mark بدون anchor، بازه و جوینینگ، افراز دلخواه متن)،
     فونت مصنوعی `tests/data/libstb-fa-gpos-test.ttf` (+ `make_mark_test_font.py`؛ مقدارهای دست‌حساب‌شده با HarfBuzz هم یکی بود)،
     `tests/python/test_sample_fonts.py::test_vowelled_persian_text_is_positioned_like_harfbuzz_...` (Vazirmatn Regular، 300 متن، kern روشن، ترتیب دلخواه marks، صفر اختلاف).
     تست قدیمی HarfBuzz همان فایل حالا `kerning="none"` می‌دهد (چون kerning عربی حالا کار می‌کند و آن تست kern را خاموش می‌کند).
   - **مقایسه با HarfBuzz روی فونت‌های واقعی** (فقط محلی، فونت‌ها در repo نیستند؛ از releaseهای https://github.com/MohammadRaziei/fonts: `fa-Vazirmatn`، `fa-MjSeries`،
     `fa-pro-archive`، با `curl -L .../releases/download/<tag>/fonts.zip`؛ API گیت‌هاب rate-limit بود): 300 متن تصادفی حرکت‌دار، kern روشن:
     Vazirmatn (Regular، Bold، Thin)، Scheherazade و Lateef **300 از 300 دقیق**؛ IRANSans 279؛ Amiri حدود 171 از 268؛ Noor_e_Quran 234 از 291.
     `tools/compare_with_harfbuzz.py` همین مقایسه را اجرا می‌کند.
   - docs: `CHANGELOG.md`، `docs/guide.md`، `README.md`، کامنت‌های `include/stb/font.hpp`.

پیشنهاد commit: پنج commit جدا (بازنامگذاری، اصلاح ویندوز، logging در C++، پل پایتون، logging کتابخانه و ADRها)، بعد commitهای کوچک
(WOFF1، اصلاح تست numpy، `font::shape`، handlerهای OS log، و برای بخش 9: «GPOS positioner» (gpos.*، otl، text_shaper، font.cpp، تست‌ها)،
«glyph_kind» و «shape با بازه» جدا از آن).

## کارهای باز (به ترتیب پیشنهادی)

1. **CI را روی ویندوز، macOS و Android بررسی کن:** `font::shape` و handlerهای OS log حالا روی لینوکس بیلد و اجرا شدند (11 تست shape
   و تست‌های `logging_os` پاس؛ انتظارهای clusterهای فارسی درست بودند)، ولی `src/util/logging_os.cpp` روی macOS (os_log) و ویندوز
   (Event Log) و Android (logcat) هنوز اجرا نشده و ویندوز/ARM/MSVC هم برای اصلاحات این دوره. هر خطای CI احتمالاً از اینهاست.
2. **`font::shape` (انجام شد، روی لینوکس اجرا و پاس):** `include/stb/font.hpp` (`text_direction`، `shape_options`، `shaped_glyph`، `font::shape`)،
   پیاده‌سازی در `src/font/font.cpp`. خط لوله: `glyph_record::cluster` (`gsub.hpp`) تا آخر می‌رود؛ نوع داخلی `shaped_glyph` شد `visual_glyph`
   (نام عمومی آزاد شود) و حالا `cluster` دارد؛ `text_shaper::shape(text, shaper_options{direction, ligatures})`؛ `bidi::resolve(classes,
   base_dir)`؛ `arabic_layout::plan_plain` همان plan بدون `liga/clig` است. تصمیم‌ها: مکان marks: از GPOS (بخش 9) و برای mark بی‌anchor
   از ink boxها در واحد فونت؛ `do_layout` به `shape` تبدیل نشد تا pixel goldenها نشکنند ولی هر دو از همان خروجی `visual_glyph` می‌خوانند؛
   kerning به `x_advance` گلیف اول جفت اضافه می‌شود؛ markها جفت را نمی‌شکنند؛ `'\n'` گلیف 0 با cluster خودش؛ `'\r'` حذف؛ هر خط جدا.
   **محدودیت شناخته‌شده:** GSUB فقط برای متن راست‌به‌چپ اجرا می‌شود (مثل `draw_text`)، پس `ligatures` روی متن لاتین اثری ندارد (liga لاتین
   هنوز اجرا نمی‌شود)؛ `unicode-bidi: embed/override` پشتیبانی نمی‌شود. بایندینگ پایتون: `Font.shape` (بخش «پایتون: API فونت» پایین).
   تست: `tests/cpp/test_font_shape.cpp` (اجرا شد، پاس).
2b. **handlerهای OS log (انجام شد؛ فقط لینوکس/syslog اجرا شد):** `include/stb/logging_os.hpp` (`syslog_handler`، `android_handler`، `unified_log_handler`،
   `debug_string_handler`، `event_log_handler`، ماکروهای `STB_LOG_HAS_*`)، `src/util/logging_os.cpp`، `src/util/logging_os_rank.hpp` (نگاشت سطح به
   ۵ severity، قابل تست روی همه‌ی پلتفرم‌ها)، لینک `advapi32` (ویندوز) و `log` (اندروید) در `libstb_apply_core_build_settings`. **کد از aixlog
   کپی نشده** (از API خود سیستم‌عامل‌ها نوشته شد)، پس در `NOTICE.md` چیزی ثبت نشد؛ اگر خواستید نام الهام را ذکر کنید بگویید. ثبت مکان و `exception()`
   اضافه نشد (فقط اگر کاربر خواست). تست: `tests/cpp/test_logging_os.cpp`. نکته: syslog یک اتصال برای کل پروسه دارد (`openlog`)؛ در Event Viewer
   بدون message file متن بعد از «description cannot be found» می‌آید.
3. **WOFF2:** نیاز به Brotli (decoder حدود چند صد KB داده‌ی دیکشنری)؛ فقط اگر novasvg خودش decode نکند. (WOFF1 تمام شد، بالا ببین.)
4. **بایندینگ پایتون برای API فونت: تمام شد (commit نشده).** بخش «پایتون: API فونت» پایین را ببین. handlerهای OS log و کلاس‌های
   `get_logger/handler/basic_config` عمداً بایند نشدند (پایتون `logging` و handlerهای خودش را دارد و پل همه‌ی logها را به آن می‌فرستد).
6. kernel دستی SSE2 برای premultiply (الان auto-vectorize؛ جهت مستقیم روی alpha نیمه‌شفاف فقط حدود 1.3x مرجع)؛ NEON/arm64/MSVC/ویندوز اجرا نشده.
7. thread برای کارهای دیگر (blend با حالت‌های float، JPEG encode) فقط بعد از اندازه‌گیری روی ماشین چندهسته‌ای. کارهای حافظه‌محور
   (premultiply، flip، convert) عمداً بدون thread. `nproc` ماشین قبلی 1 بود.
8. بایندینگ‌های تصویر پایتون موقع کار سنگین GIL را آزاد نمی‌کنند (فونت‌ها می‌کنند). آزاد کردن هزینه دارد (چند ده تا چند صد ns و ممکن است
   تا یک switch interval برای گرفتن دوباره صبر کنی)، پس فقط وقتی کار حدود 50 تا 100 میکروثانیه یا بیشتر است. آستانه‌ی بهینه برای تصویر را
   باید اندازه‌گیری کرد (مثلاً بر اساس تعداد پیکسل)؛ تغییر API نیست.
9. بنچمارک rasterizer (fill/stroke نسبت به plutovg و Pillow/cairo)؛ تأیید novasvg روی goldenهای خودش (باید با تلرانس 0 برابر باشد؛ اگر
   نبود اول تفاوت FMA/پرچم کامپایل را بررسی کن).
10. **سؤال بی‌پاسخ: آیا `font` هنوز باید pimpl باشد؟** نظر من: بله (هدرهای داخلی را از هدر عمومی بیرون نگه می‌دارد؛ ABI پایدار؛
    `shared_ptr<const impl>` یعنی «کپی ارزان، immutable، thread-safe»، که novasvg روی آن حساب کرده). **کامنت‌های کهنه اصلاح شد:** `include/stb/font.hpp` (بالای فایل و pimpl)، `src/font/font.cpp` و docstring بالای `font.py`
    دیگر نمی‌گویند موتور stb_truetype است؛ حالا «موتور خود libstb» و «reader مرزها را چک می‌کند ولی fuzz نشده» (همان جمله‌ی `docs/guide.md`).
    تناقض guide/هدر درباره‌ی GPOS حل شد: کد (`face.cpp`) و تست (`test_kerning_modes_pick_gpos_or_the_kern_table`) نشان می‌دهند GPOS pair
    adjustment (lookup نوع ۲، فقط advance گلیف اول) خوانده می‌شود، پس `docs/guide.md` و `checklist.md` اصلاح شدند. (بخش 9 بالا: بعداً GPOS
    کامل‌تر شد؛ فقط cursive و device tables نیستند). ورودی تاریخی `CHANGELOG.md` (نسخه‌ی قدیمی) عمداً دست نخورد.
12. **GPOS، کارهای باقی‌مانده (از بخش 9):**
    - **cursive attachment (lookup نوع 3, feature `curs`):** پیاده نشده؛ احتمالاً علت اصلی اختلاف با HarfBuzz روی Amiri و Noor_e_Quran (در مقایسه‌ی بخش 9 فقط 60 تا 80 درصد
      متن‌ها یکی‌اند)؛ تأیید نشده، اول `curs` را در HarfBuzz خاموش کن و ببین اختلاف می‌ماند یا نه (اختلاف Amiri با `curs` خاموش هم ماند، پس شاید علت دیگری هم باشد).
    - **IRANSans:** 21 از 300 متن با HarfBuzz فرق دارد (حداکثر 150 واحد)، نمونه: `چكّْ فّغٌجٌپٍ جًشْژُ`؛ علت بررسی نشده (حدس: ترتیب marks از `mark_order` برای marks خاص، یا `abvm`/`blwm`).
    - kerning لاتین هنوز از `face.glyph_kerning` می‌آید (اسکن همه‌ی lookupهای نوع 2 بدون انتخاب feature/script، فقط جفت glyph، بدون context)؛ برای یکدستی می‌توان آن را هم به
      `positioner` برد (script `latn`/`DFLT`)، ولی `glyph_kerning(l, r)` به‌دلیل context نمی‌تواند نتیجه‌ی کامل بدهد (در docs هم بنویس).
    - ZWNJ، متن لاتین داخل خط عربی (حالا `kerned` فقط برای glyph عربی است)، و `font::kerning(char32_t...)` قدیمی دست نخوردند.
    - چند فونت واقعی (Vazirmatn) را به `tests/` اضافه نکردم؛ فقط Regular که از قبل در `data/fonts` بود در تست HarfBuzz استفاده می‌شود.
    - **issueهایی که کاربر خواست متنشان نوشته شود (برای GitHub):** (1) kerning زمینه‌ای Vazirmatn (انجام شد)، (2) ترتیب marks (انجام شد)، (3) mark بی‌حرف (انجام شد). هر سه در بخش 9 حل شدند؛ متن‌ها فقط در چت بودند.
11. `checklist.md`: تعداد تست‌ها و بخش «قدیمی‌ها» کامل به‌روز نشده (فقط آیتم‌های جدید اضافه شده‌اند).

## کار با build و تست (همه با CMake)

```
pip install cmake ninja nanobind pytest numpy pillow fonttools --break-system-packages
cmake -S . -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTB_BUILD_PYTHON=ON -DSTB_BUILD_EXAMPLES=ON
cmake --build /tmp/b -- -j2                       # همه چیز (یک هسته: چند دقیقه؛ آن را detach کن: setsid nohup ... &)
cmake --build /tmp/b --target test_stb_cpp        # فقط تست C++ (utest)
cd /tmp/b && ctest                                # کل ctest
PYTHONPATH=/tmp/b/python/install python3 -m pytest tests/python -q     # تست پایتون روی ماژول بیلدشده
./tests/cpp/test_stb_cpp --filter='libstb_logging_tests.*'              # فیلتر utest
# بنچمارک premultiply:  cmake --build /tmp/b --target stb_bench_premultiply
# بدون dispatch AVX2:   -DCMAKE_CXX_FLAGS=-DSTB_NO_SIMD_DISPATCH
# TSan: -DCMAKE_CXX_FLAGS="-fsanitize=thread -g" (و linker flags) سپس test_stb_cpp --filter=libstb_threads_tests.*
```

نکته: `pgrep -f "cmake --build"` در یک دستور bash خودش را هم پیدا می‌کند؛ برای دیدن اجرای build از `pgrep -x ninja` استفاده کن.

## تصمیم‌ها از چت‌های قبل

- ذخیره‌ی پیش‌فرض `stb::image` همیشه straight RGBA می‌ماند (نه permuted/premultiplied). فرمت opt-in premultiplied فقط اگر بنچمارک واقعی novasvg لازمش کرد.
- premultiply: امضا همان امضای issue #1 (`dst, dst_stride, src, src_stride, width, height`، stride بایتی، درجا مجاز). ورودی نامعتبر
  (`c > a`) در جهت معکوس مثل ذخیره‌ی `uint8_t` wrap می‌شود. **فرض من: مرجع novasvg هم همین است، تأیید نشده.**
- thread: پیش‌فرض auto (CPUهای مجاز: affinity و cgroup)، سقف است نه الزام؛ هر thread اضافه حدود 250us کار می‌خواهد؛ بدون pool؛ خروجی
  بایت‌به‌بایت با تک‌thread یکی. ثابت‌های تخمین (1.0 ns به‌ازای هر نمونه، 0.3 برای nearest) از تک‌هسته‌ی ماشین قبلی‌اند و باید روی چندهسته‌ای تنظیم شوند.
  `parallel_for` فعلاً مصرف‌کننده ندارد.
- نام‌ها: `sformat` (نه printf در نام). `STB_MIN/STB_MAX` (در `stb/export.hpp`) جای `(std::min)(...)` در کل ریپو.
- commitهای قبلی: `0f3c5d0` issue #1 (`rgba_to_premultiplied_argb` / `premultiplied_argb_to_rgba`، SIMD)، `685f126` threading
  (`thread_count/set_threads/thread_scope`، `LIBSTB_THREADS`، `src/util/parallel.hpp`)، `8e76e18` `sformat/vsformat/sformat_to`،
  `657ae77` API گلیف-ایندکس `stb::font` (بخش الف novasvg)، `8845b4d` و `0e84241` issue #2 (rasterizer برداری).

## نکته‌های فنی که زمان تلف می‌کنند

- utest: `UTEST_PRINTF` آکولاد ندارد (داخل `if` همیشه چاپ می‌کند: `{}` بگذار)؛ `ASSERT_EQ` روی `std::string` کار نمی‌کند (از `==` یا یک ماکروی
  `ASSERT_SAME` محلی استفاده کن)؛ عبارت assert نباید `%` داشته باشد؛ `<< message` ندارد. داخل ماکروی assert کاما در `point{0, 0}` ممنوع است (از `pt(x, y)`).
- فونت‌های تست مصنوعی: `tests/data/make_test_font.py` و `make_outline_test_fonts.py` (curves، composite، GPOS و kern، CFF، `.ttc`)؛ با `pip install fonttools` بازتولید می‌شوند.
- `metrics(px)` مقیاس را از (ascent - descent) می‌گیرد، نه `units_per_em`؛ برای em در SVG از `design_metrics().units_per_em` استفاده کن.
- `glyph_kerning(automatic)`: اگر فونت GPOS دارد فقط GPOS؛ `kern_table` فقط جدول kern. `face_count(path)` کل فایل را می‌خواند. `glyph_info` عمداً `noexcept` نیست.
- هدر `export.hpp` در MSVC هشدارهای C4251/C4275 را خاموش می‌کند؛ کلاس‌های export شده می‌توانند عضو `std::` داشته باشند.
- برای printf-check روی متد عضو، اندیس‌ها یکی بیشتر است (`this` آرگومان 1): `STB_FORMAT_CHECK(2, 3)`.

## این دور: `data/`، مثال‌ها، تست‌ها (تمام شد، commit نشده)

درخواست کاربر: یک پوشه‌ی `data` در ریشه با چند فونت و تصویر (مثل cameraman و lena) که مثال‌ها و تست‌ها با آن‌ها کار کنند.

- **`data/`** (راهنما و لایسنس هر فایل: `data/README.md`؛ `NOTICE.md` هم بخش دارد): `images/` شامل `camera.png` (CC0)، `astronaut.png` (NASA، public domain)،
  `chelsea.png` (CC0)، `rocket.jpg` (JPEG واقعی، public domain)، `badge.png` (RGBA، ساخته‌شده با libstb توسط `data/make_badge.py`)؛ `fonts/` شامل
  Vazirmatn Regular و Bold (OFL 1.1، فایل‌های دست‌نخورده‌ی upstream) و `OFL.txt`. **Lena عمداً نیست** (عکس Playboy است و در مخزن MIT قابل
  توزیع نیست؛ cameraman قدیمی هم همین شک را دارد و scikit-image عکس CC0 جایگزین کرده؛ `camera.png` همان است). `tests/data/` همان فونت‌های ساختگی
  برای عددهای دقیق است و عوض نشد. `data/` داخل wheel نمی‌رود.
- **مثال‌ها:** همه‌ی مثال‌های پایتون (01 تا 11 و 13 تا 15) و 4 نوت‌بوک از `data/` می‌خوانند (به‌جای گرادیان ساختگی و فونت سیستم/matplotlib). برنامه‌های C++ بدون
  آرگومان اجرا می‌شوند (`LIBSTB_DATA_DIR` را `examples/cpp/CMakeLists.txt` تعریف می‌کند و خروجی به `./output/` می‌رود). **جدید:** C++ `font_text`، `vector_text`،
  `limits_and_zlib`، `logging_and_threads`؛ پایتون `13_font_glyphs_and_shape.py`، `14_untrusted_input_and_zlib.py`، `15_logging_threads_simd.py`.
  `05_font_render.py` هم متن کهنه‌ی «stb_truetype» را از دست داد. همه با CMake بیلد (صفر warning) و اجرا شدند.
- **تست‌ها:** `tests/python/sample_data.py` (مسیرها)، `test_sample_data.py`، `test_sample_fonts.py`، `tests/cpp/test_sample_data.cpp` (+ `LIBSTB_DATA_DIR` در
  `tests/cpp/CMakeLists.txt`). نکته‌ها از اجرا: ریسایز پیش‌فرض در نور خطی است (روی عکس 0.6 تا 6.2 سطح روشن‌تر از میانگین مقادیر؛ `Resizer(srgb=False)` میانگین را حفظ می‌کند)؛
  JPEG گریِ نوشته‌شده سه‌مؤلفه‌ای است؛ شکل دادن فارسی با HarfBuzz روی Vazirmatn واقعی برای 588 متن تصادفی بدون هیچ اختلافی در گلیف و advance است.
- **باگ واقعی پیدا و درست شد** (`bind_image.cpp`): پیام `nanobind: leaked 1 instances!` آخر اسکریپت وقتی `shared = np.from_dlpack(img)` و
  `back = Image.from_dlpack(shared)` در globals بود. علت: `KeepAlive` فقط وقتی `Py_IsInitialized()` درست بود آزاد می‌کرد و آن موقع شروع finalization غلط است. حالا
  `nb::is_alive()`. تست: `test_gc.py::test_no_leak_report_at_exit_for_an_image_over_an_array_made_from_an_image` (روی ماژول قدیمی fail می‌شد).
  **هنوز باز:** هر کلاسی که در `__main__` تعریف شود و جای دیگری (مثلاً handler پایتون `logging`) نگه داشته شود، globals را زنده نگه می‌دارد و nanobind هنگام خروج
  می‌گوید Imageهای globals leak شده‌اند؛ مثال 15 از `logging.handlers.BufferingHandler` استفاده می‌کند تا این شکل پیش نیاید. راه کلی `nb::set_leak_warnings(false)` است (استفاده نشد).
- **دو اشتباه مستند اصلاح شد:** (1) `pixel_height` در `font::metrics`/`draw_text` ارتفاع descent تا ascent است (hhea)، نه em (هدر «em-height» می‌گفت)؛ برای هماهنگی با
  `draw_text` مقیاس خط‌های برداری `size / (ascent - descent)` است (نه `units_per_em`)؛ `font.hpp`، `guide.md`، docstring `design_metrics` و مثال‌ها اصلاح شدند.
  (2) ترتیب `matrix`: هر فراخوانی روی نقطه اول اعمال می‌شود، پس «scale، بعد move» یعنی `translate(...).scale(...)` (دو قطعه‌ی README برعکس بود).

## پایتون: API فونت (تمام شد، commit نشده)

API تأییدشده توسط کاربر (طبق قاعده‌ی «اول API را توصیف کن»): روی `libstb.Font`، همه در واحد فونت با y رو به بالا.
`glyph_index(char)`، `glyph_count`، `glyph_info(glyph) -> GlyphMetrics`، `design_metrics -> DesignMetrics`، `outline(glyph)`
(همان tuple‌های `Outline`، پس `Outline(font.outline(g))` کار می‌کند)، `glyph_kerning(left, right, mode="automatic")`،
`Font.face_count(source)`، `shape(text, *, direction="auto", kerning="automatic", ligatures=True) -> list[ShapedGlyph]`.

- کد: `src/bindings/python/bind_font.cpp` (+ `command_tuple` که از `bind_outline.cpp` بیرون آمد و در `binding.hpp` اعلام شد، تا کپی نشود)،
  `libstb/font.py` (سه NamedTuple)، `libstb/__init__.py` (export). تست: `tests/python/test_font.py` (بخش‌های «glyph-index API»، «Font.shape»
  و «a vector renderer written in Python»؛ از جمله برابری پیکسلی `fill_outline` با `draw_text`).
- خطا: اندیس منفی یا بزرگ‌تر از 2**32-1 `ValueError`؛ اندیس بعد از گلیف‌ها «هیچ» است (outline خالی، metrics صفر) نه خطا، مثل C++.
- GIL: فقط `shape` برای متن 512 بایت UTF-8 یا بیشتر آزاد می‌کند (اندازه‌گیری: 0.2 تا 0.4 میکروثانیه به‌ازای هر بایت)؛ `glyph_index`،
  `glyph_info`، `outline`، `glyph_kerning` کار چند میکروثانیه‌ای‌اند و GIL را نگه می‌دارند.
- مستندات: `docs/guide.md` («From Python»)، `CHANGELOG.md`.

## پایتون: `Image.to_pil()` بدون کپی برای L و RGBA (تمام شد، commit نشده)

به درخواست کاربر («خودکار و بدون کپی»): `to_pil()` برای مود `L` و `RGBA` با `PILImage.frombuffer(..., "raw", mode, 0, 1)` حافظه‌ی تصویر را
به اشتراک می‌گذارد (اندازه‌گیری: 1 ms برای 1080p RGBA و 24 ms برای 4000x3000 کپی می‌شد، حالا حدود 5 میکروثانیه). `RGB` و `LA` هنوز کپی
می‌شوند چون Pillow آن‌ها را 4 بایت به‌ازای هر پیکسل نگه می‌دارد. تصویر Pillow `readonly` است و در اولین نوشتن کپی می‌شود، پس هرگز در `Image`
نمی‌نویسد؛ ولی تغییر پیکسل‌های `Image` (از `numpy()` یا آرایه‌ای که wrap کرده) در تصویر Pillow دیده می‌شود. `img.to_pil().copy()` مستقل است.
هیچ پارامتر جدیدی اضافه نشد (بحث `copy=` کنار گذاشته شد). `from_pil` همچنان کپی می‌کند (Pillow فقط `tobytes()` می‌دهد). تست‌ها:
`tests/python/test_pillow_convert.py`. `move` (null کردن منبع) عمداً نیست: Pillow مالکیت حافظه‌ی بیرونی را نمی‌گیرد و نگه داشتن مرجع کافی است.

## rasterizer برداری (issue #2): تمام شد، commit شده

مسئله: https://github.com/MohammadRaziei/libstb/issues/2. کارهای باقی‌مانده بالا (بنچمارک، تأیید novasvg) هستند.

### API (C++ و پایتون هم‌نام)
- `stb/outline.hpp`: `matrix` (قرارداد SVG، `translate/scale/rotate/shear` به نقطه‌ی اول اعمال می‌شوند و زنجیره‌ای‌اند، `then`، `map`، `inverse`)،
  `outline` (`move_to/line_to/quad_to/cubic_to/close`، `add_rect/add_rounded_rect/add_ellipse/add_circle`، `add_outline/add_commands(..., matrix)`،
  `transform/transformed`، `dashed`، `bounds`، `current_point`).
- `stb/raster.hpp`: `fill(image&, outline, color, fill_rule, draw_options)`، `stroke(image&, outline, color, stroke_style, draw_options)` و سطح پایین
  `rasterize_fill/rasterize_stroke(outline, ..., matrix, clip_rect, span_sink)` که coverage را به‌صورت `span_view` دسته‌ای گزارش می‌کنند.
  `draw_options` = matrix + blend + opacity. `canvas::add_outline` → `outline_item`.
- پایتون: `Matrix`، `Outline`، `Image.fill_outline/stroke_outline` (کپی برمی‌گردانند)، `Outline.fill_mask/stroke_mask` (تصویر gray)، `Canvas.add_outline`.

### تصمیم‌ها
- الگوریتم‌ها پورت FreeType (از طریق plutovg) هستند، نه vendored. روی 319 صحنه (شامل 240 صحنه‌ی fuzz) بایت‌به‌بایت با plutovg برابر است.
  حساب ثابت‌نقطه با `int64` است (روی همه‌ی پلتفرم‌ها یکسان)؛ کل `src/draw` با `-ffp-contract=off` ساخته می‌شود.
- حذف‌شده‌ها: بخش conic، memory pool و band بندی (با `std::vector`؛ نتیجه یکی است).
- `outline::stroked()` عمداً **نیست**: stroke در فضای پیکسل با دقت 1/64 پیکسل ساخته می‌شود (مثل plutovg). به‌جایش `rasterize_stroke` و `stroke` هست.
  `outline::dashed` در فضای خود outline کار می‌کند.
- عرض stroke با میانگین scale ماتریس ضرب می‌شود و dash قبل از ماتریس بریده می‌شود (رفتار plutovg).
- مختصات NaN/بی‌نهایت: چیزی کشیده نمی‌شود؛ بزرگ‌تر از 1e6 به 1e6 محدود می‌شود. dash نامعتبر (منفی، NaN، مجموع 0) = خط پر.
- هر چیز مخصوص SVG (parse path، arc، gradient، clip-path، mask) عمداً در novasvg می‌ماند.

### تست
- `tests/cpp/test_outline.cpp`، `test_raster.cpp`، `test_raster_reference.cpp`؛ `tests/python/test_outline.py`.
- مرجع plutovg: `tests/tools/raster_reference/` (`gen_scenes.py` → `scenes.h`، `reference.c` با plutovg → `reference_hashes.h`). برای بازتولید:
  دستور بالای `reference.c` را اجرا کن و خروجی را در `reference_hashes.h` بگذار. برای پیدا کردن اولین پیکسل متفاوت:
  `STB_RASTER_DUMP=dir ./test_stb_cpp` و `./reference dir2` و فایل‌های `.bin` را مقایسه کن.
- ASan/UBSan روی تست‌های raster/outline/matrix تمیز بود. یک یافته‌ی UBSan از قبل در کد resize/SIMD هست (store ناهم‌تراز `double` در `emmintrin.h`)؛ ربطی به این تغییرها ندارد.

## 2026-11-09: بررسی leak و issue #4 (فقط بررسی، کدی عوض نشد)

- **leak:** روی بیلد لینوکس (CPython 3.12) ۵۰۰۰ تکرار از copy، DLPack، resize، encode، to_pil، Font.shape، draw_text، Canvas و مسیر خطا: RSS ثابت (36.6 MB). پیام
  `nanobind: leaked ...` در خروج فقط با thread daemon که هنوز Image نگه داشته بازتولید شد (رفتار CPython). چهار شکل دیگر (handler در `__main__`، handler نگه‌دارنده‌ی Image،
  BufferingHandler با DLPack، cycle ساده) پیام ندادند؛ جمله‌ی «هنوز باز» بالا در بخش leak احتمالاً قدیمی است (مثال 15 را اجرا نکردم).
  دو جای عمدی: `bridge_state` در `bind_logging.cpp` هرگز آزاد نمی‌شود و `KeepAlive` بدون interpreter delete نمی‌کند. پیشنهاد (تأیید نشده): وصل کردن `bridge_state` به teardown ماژول و تست «خروج بدون پیام».
- **issue #4** (novasvg نسخه‌های محلی دارد چون libstb ندارد): ۱) Porter-Duff و `blend_mode::exclusion`، ۲) رنگ CSS (۱۴۸ نام، rgb/hsl، `color::try_parse`)، ۳) `matrix::map_rect` و `map` آرایه‌ای،
  ۴) `outline::arc_to`، ۵) `outline::tight_bounds`. API پیشنهادی در چت نوشته شد و **هنوز تأیید کاربر نیامده**؛ پیاده‌سازی نشده. ترتیب پیشنهادی: ۵، ۳، ۴، ۲، ۱.

## 2026-11-09 (بعدازظهر): issue #4 پیاده شد و روی لینوکس تست شد

وضعیت: لینوکس/gcc با CMake، بدون warning؛ C++ ۴۷۷ تست پاس، پایتون (شامل `tests/python/test_issue4_extras.py`) پاس. **ویندوز/macOS/ARM را CI باید نشان بدهد.**
- `bind_logging.cpp`: `bridge_state` با hook در atexit آزاد می‌شود (handler برداشته، بعد state زیر GIL پاک). تست «خروج بدون پیام leak» در `test_issue4_extras.py`.
- `outline`: `matrix::map(const point*, point*, n)`، `matrix::map_rect(outline_bounds)`، `outline::arc_to(...)`، `outline::tight_bounds()` (نوع `rect` جدید ساخته نشد؛ `outline_bounds` بالاتر آمد).
- `color`: `color::try_parse(string_view, size_t* used)`، ۱۴۸ نام CSS (`src/draw/css_colors.hpp`، با Pillow و matplotlib چک شده)، `rgb()/rgba()/hsl()/hsla()`؛ `from_string` برای رشته‌های دارای `(` از همین parser می‌رود.
- `image::blend`: `blend_mode::exclusion`، `enum class composite_op` (۱۳ عملگر؛ `exclusive_or` چون `xor` کلمه‌ی کلیدی است) و پارامتر آخر `op`؛ فقط داخل مستطیل overlay اعمال می‌شود. `canvas::image_item::composite(op)` (و `CanvasImage.composite`) وصل شد. `draw_options::composite`، `canvas::outline_item::composite`، `Image.fill_outline/stroke_outline(composite=)` و `CanvasOutline.composite` هم وصل شد با معنای coverage-weighted (مثل Skia): عملگر روی bounding box با رنگ در alpha کامل اجرا می‌شود و هر پیکسل پوشیده‌شده به‌اندازه‌ی coverage به نتیجه نزدیک می‌شود (ترکیب premultiplied)؛ بیرون شکل دست‌نخورده می‌ماند. کد در `paint_composite` در `src/draw/raster.cpp`.
- Python: `Outline.arc_to`، `Outline.tight_bounds`، `Matrix.map_rect`، `Matrix.map_points`، `BlendMode.EXCLUSION`، `CompositeOp`، `Image.blend(..., op=)`.
- CI ویندوز run اول: `std::min/max` در تست‌ها خطا داد (macro در windows.h). در تست‌ها از `STB_MIN/STB_MAX` استفاده شود. دو warning قدیمی هم ریشه‌ای رفع شد (`fopen` در test_sample_data با ifstream، `utest_result` بلااستفاده در test_logging_os با یک assertion واقعی).
- docs/guide.md و CHANGELOG به‌روز شدند.

## 2026-11-10: `image::premultiplied()` / `unpremultiplied()` (تأیید کاربر: پیشنهاد «الف»)

- متد خالص const که کپی جدید برمی‌گرداند؛ ترتیب بایت‌ها همان R,G,B,A می‌ماند و `image` فلگ premultiplied ندارد (ذخیره‌ی پیش‌فرض همچنان straight RGBA). فقط `rgba` و `gray_alpha` معنا دارند، بقیه کپی ساده.
- کرنل: `premultiply_row<premultiply_kind>` با چهار نوع (`to_argb`، `from_argb`، `to_rgba`، `from_rgba`) در `src/image/kernels.hpp`؛ حساب هر کانال در `premultiply_channel` / `unpremultiply_channel` مشترک است (gray_alpha هم از همین استفاده می‌کند). همان integerهای توابع آزاد، با همان dispatch (avx2 / sse2 یا neon / scalar). gray_alpha بدون SIMD است.
- تست: `tests/cpp/test_premultiply.cpp` (همه‌ی جفت‌های (c, a) روی هر backend، سازگاری با توابع ARGB، gray_alpha، wrap) و `tests/python/test_premultiply.py`.
- issueهای جدید `libstb-issues (2).md`: #7 (hsl .5) قبلاً رفع شده؛ #8 (`font::shape` برای LTR از GSUB/GPOS رد می‌شود) و #9 (نوع/فرمت premultiplied در `image`) هنوز بررسی و پیاده نشده‌اند. #9 همان گزینه‌ی «ب» است که کاربر برای متدها رد کرد، پس پیشنهاد API جدید لازم دارد.

## 2026-11-10: `premultiplied_image` (issue 9 de novasvg, گزینه ۲)

- نوع جدا و ایزوله، نه فرمت جدید در `image`: `stb::premultiplied_image` (کلمه‌ی `0xAARRGGBB`، stride بایتی با padding مجاز، `wrap` با pointer هم‌تراز ۴ و stride مضرب ۴، `from_image` از هر فرمت، `to_image`، `copy` صریح، move-only). فقط `include/stb/image.hpp` و `src/image/ops.cpp`.
- پایه‌ی مشترک `stb::detail::image_base` (width، height، `data_`، `owner_deleter`، ctor/dtor protected) که `image` و `premultiplied_image` از آن ارث می‌برند و با هم ارتباطی ندارند (پس `blend`، `to_png` و `resize` روی premultiplied وجود ندارد). `image` همان رابط public قبلی را دارد؛ فقط `channels_` و `stride()` (محاسبه‌ای) در خودش مانده. اسم `detail::image_base` انتخاب من بود (جایگزین `_image_base`): تغییرش یک rename است.
- Python: `PremultipliedImage` (`from_image`، `to_image`، `copy`، ویژگی‌های `width`، `height`، `stride`، `empty`، و `__array_interface__` برای نمای uint32 بدون کپی). `wrap` در Python bind نشده (نیاز به GC و keep-alive دارد).
- `stride()` در پایه نیست: `image` آن را از `width * channels` حساب می‌کند و `premultiplied_image` عضو خودش را دارد.

## 2026-11-10: شکل‌دهی متن LTR (issue 8 de novasvg)

- `text_shaper::shape_line` برای خط بدون حرف RTL دیگر «یک glyph برای هر نویسه» نیست: `shape_ltr` متن را به runهای هم‌اسکریپت (latn، grek، cyrl؛ فاصله/رقم/نقطه‌گذاری اسکریپت قبلی را می‌گیرد) می‌شکند و برای هر run از GSUB (`ccmp`، `locl`، `rlig`، `calt`، `liga`/`clig`، `rclt`) و GPOS (`kern`، `mark`، `mkmk`، ...) همان اسکریپت استفاده می‌کند. اسکریپت‌های دیگر (CJK، تایلندی، ...) و فونتی که feature ندارد همان مسیر سریع قبلی را دارند.
- `arabic_layout` (اسم قدیمی ماند) حالا `ltr[3]` (`script_layout`: plan و plan_plain و positioner برای هر اسکریپت) و `shapes_ltr` هم دارد؛ GDEF و فهرست lookupهای GSUB با بخش عربی مشترک است و اولین بار که هر متنی با فونت شکل داده شود parse می‌شود (نه موقع open).
- `font::shape`: `kerning_mode::kern_table` فقط جدول `kern` قدیمی است؛ kerning مربوط به GPOS شکل‌دهنده (`vg.kern` و `kerned`) فقط در حالت `automatic` اضافه می‌شود.
- اعتبارسنجی: با HarfBuzz (uharfbuzz 0.57) روی رشته‌های تصادفی تک‌اسکریپتی DejaVu Sans (latn، grek، cyrl) و فونت مصنوعی: glyph و cluster (سطح MONOTONE_CHARACTERS) و advance صفر اختلاف؛ جای علامت‌ها (offset) روی فونت مصنوعی یکی است. فرق‌ها: HarfBuzz قبل از شکل‌دهی نویسه‌ها را compose می‌کند (e + U+0301 ← é)، ما نه؛ و کلمه‌ی لاتین داخل خط RTL هنوز شکل‌دهی نمی‌شود.
- تست: `tests/cpp/test_ltr_shaping.cpp`، `tests/python/test_ltr_shaping.py` (با مقایسه‌ی HarfBuzz اگر نصب باشد)، فونت `tests/data/libstb-latin-test.ttf` از `make_latin_test_font.py`.

## 2026-11-11: issue 6 (نام و سبک فونت) و `system_fonts` (تأیید کاربر)

- ریپو این بار با `git clone https://github.com/mohammadraziei/libstb` کلون شد (HEAD `ebb68b2`؛ `premultiplied_image` و شکل‌دهی LTR در آن commit شده‌اند). این دور commit نشده است.
- API در `include/stb/font.hpp`: `font::family_name()` (name id 16 و بعد 1؛ ردیف Windows انگلیسی اول، بعد زبان دیگر، Unicode، Mac Roman؛ UTF-8)، `is_bold()`، `is_italic()` (OS/2 `fsSelection` بیت 5 و بیت 0 یا 9؛ بدون OS/2 یا کوتاه‌تر از 64 بایت: `head.macStyle`)،
  `font::scan(path|bytes)` با `font_face_info {index, family_name, bold, italic}` (face بدون `head` و `OS/2` جا می‌افتد؛ `decode_error` برای چیزی که فونت نیست و WOFF2)، `font::system_font_dirs()`، `font::system_fonts()` و `system_fonts(dirs)` با `system_font_info : font_face_info {path}` (مرتب بر اساس path و index، فایل خراب رد می‌شود، فقط یک debug log).
  `system_fonts(dirs)` را برای تست‌پذیری اضافه کردم (در پیشنهاد نبود).
- خواننده: `src/font/truetype/face_info.cpp` (`truetype::read_face_info`)؛ `scan` روی unix فایل را mmap می‌کند (نه خواندن کامل). Python: `Font.family_name/is_bold/is_italic` (property)، `Font.scan`، `Font.system_fonts`، `Font.system_font_dirs`، `FontFaceInfo`، `SystemFont` (NamedTuple).
- تست: `tests/cpp/test_font_info.cpp` (8 تست)، `tests/python/test_font_info.py` (11 تست)، فونت مصنوعی `tests/data/libstb-info.ttc` (4 face: regular، bold با کاراکتر غیر BMP و id 1 فرانسوی، italic با id 16، bold italic فقط Mac Roman بدون OS/2) و `libstb-info.woff` از `make_info_test_fonts.py`.
- نتیجه (CMake، gcc، لینوکس، `-j2`): C++ 509 تست پاس، صفر warning؛ پایتون 1683 پاس و 4 skip. ویندوز، macOS، ARM اجرا نشده‌اند (مسیرهای ویندوز و macOS `system_font_dirs` فقط کامپایل شرطی‌اند).
- docs/guide.md (نمونه‌ی C++ و Python)، CHANGELOG (Unreleased) و checklist.md به‌روز شدند؛ جمله‌ی قدیمی «فقط RTL از GSUB رد می‌شود» در guide درست شد.
- مانده: سؤال‌های باز بخش بالا (اسم `detail::image_base`، `shared_ptr` در `wrap`، `__array_interface__`، ligature پیش‌فرض)، پاسخ در novasvg و حذف خواننده‌ی sfnt تکراری آن.
