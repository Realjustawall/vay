<div align="center" dir="rtl">
  <img src=".github/vay-banner.webp" width="100%" alt="نشان وَی با نماد زاویه‌دار سبز روی زمینهٔ مشکی" />

  <p><strong>زبان برنامه‌نویسی و کامپایلر برای ساخت برنامه‌های تعاملی</strong></p>
  <p>وب · ویندوز · لینوکس · اندروید</p>

  <p>
    <a href="#شروع-سریع"><img alt="شروع سریع" src="https://img.shields.io/badge/%D8%B4%D8%B1%D9%88%D8%B9%20%D8%B3%D8%B1%DB%8C%D8%B9-CBFF28?style=for-the-badge"></a>
    <a href="VAY/spec/grammar.md"><img alt="دستور زبان" src="https://img.shields.io/badge/%D8%AF%D8%B3%D8%AA%D9%88%D8%B1%20%D8%B2%D8%A8%D8%A7%D9%86-252B35?style=for-the-badge"></a>
    <a href="VAY/examples/"><img alt="نمونه‌ها" src="https://img.shields.io/badge/%D9%86%D9%85%D9%88%D9%86%D9%87%E2%80%8C%D9%87%D8%A7-252B35?style=for-the-badge"></a>
    <a href="README.md"><img alt="راهنمای انگلیسی" src="https://img.shields.io/badge/%D8%B1%D8%A7%D9%87%D9%86%D9%85%D8%A7%DB%8C%20%D8%A7%D9%86%DA%AF%D9%84%DB%8C%D8%B3%DB%8C-252B35?style=for-the-badge"></a>
  </p>

  <p><strong>نسخهٔ ۰٫۲۳٫۰</strong> · در حال توسعه · <a href="LICENSE">مجوز ام‌آی‌تی</a></p>
</div>

## شروع سریع

نسخهٔ ۲۴ نود جی‌اس و ابزار مدیریت بستهٔ آن را نصب کنید. سپس نخستین برنامه‌تان را از روی کد منبع بسازید.

~~~sh
git clone https://github.com/Realjustawall/vay.git
cd vay/VAY
npm ci
node cli.mjs init app.vay
node cli.mjs check app.vay --policy strict
node cli.mjs build app.vay --target web --policy strict
~~~

برای دیدن شمارندهٔ نمونه، فایل `dist/app.html` را در مرورگر باز کنید. اگر می‌خواهید برنامه را با یک نشانی محلی ثابت اجرا کنید، دستور زیر را بزنید.

~~~sh
node cli.mjs run app.vay --policy strict
~~~

[نمونهٔ سلام دنیا](VAY/examples/hello.vay) یک پیام روی صفحه نمایش می‌دهد.

~~~text
@A.T{"سلام جهان"}
~~~

## با وَی چه می‌شود ساخت؟

- رابط تعاملی را با اجزای قابل‌استفادهٔ مجدد، سبک، پویانمایی و اسکریپت مرورگر بنویسید.
- از برنامهٔ `.vay` خروجی وب بگیرید یا برنامه‌های سازگار را برای ویندوز و اندروید بسته‌بندی کنید. اجرای اسکریپت‌های مرورگر به خروجی وب محدود است.
- یک برنامه را به‌شکل متن منبع، فایل دودویی یا توکن‌های مدل نمایش دهید.

[مشخصات پروژه](VAY/docs/specification/VAY_PROJECT.md) ساختار پوشه‌ها، فایل‌های همراه و مهاجرت از نسخه‌های پیشین را توضیح می‌دهد.

## پسوند فایل‌ها

| پسوند | کاربرد |
| --- | --- |
| `.vay` | برنامه و جزء رابط |
| `.vayc` | سبک |
| `.vays` | اسکریپت |
| `.vaya` | پویانمایی |
| `.vaylib` | کتابخانهٔ اجزای رابط |
| `.vayjslib` | کتابخانهٔ جاوااسکریپت |
| `.vayb` | فایل دودویی کامپایل‌شده |

## کد منبع و مستندات

| بخش | محتوا |
| --- | --- |
| [کامپایلر و محیط اجرا](VAY/) | خط فرمان، کامپایلر، محیط اجرای ری‌اکت، میزبان‌های بومی و آزمون‌ها |
| [نمونه‌ها](VAY/examples/) | شمارنده، دفتر موجودی و نمونه‌های مسیریابی |
| [راهنمای معماری](VAY/docs/ARCHITECTURE-fa.md) | معرفی ساختار و بخش‌های اصلی پروژه |
| [راهنمای کامپایلر](VAY/README.md) | شیوهٔ ساخت برای هر سکو، ابزارها و قابلیت‌ها |
| [وضعیت آزمون‌ها](VAY/STATUS.md) | نتایج آزمون و سکوهای بررسی‌شده |

برای اجرای آزمون‌ها، در پوشهٔ `VAY/` دستور `npm test` را بزنید.

## ساخت پخش‌کنندهٔ نمونه

[اسپیندل](Spindle/README-fa.md) نمونه‌ای از یک پخش‌کنندهٔ صوتی است. پس از نصب وابستگی‌ها، از پوشهٔ `VAY/` دستورهای زیر را اجرا کنید.

~~~sh
cd ../Spindle
node ../VAY/cli.mjs check spindle.vay --policy strict
node ../VAY/cli.mjs build spindle.vay --target web --policy strict
~~~

خروجی وب در `Spindle/dist/spindle.html` ساخته می‌شود.

## مجوز

وَی با [مجوز ام‌آی‌تی](LICENSE) منتشر می‌شود. دارایی‌های شخص ثالث همراه پروژه، مجوزهای خودشان را دارند.

[راهنمای هسته و پایگاه‌های داده](VAY/docs/CORE.md) · [مرجع زبان و رنگ‌بندی‌ها](VAY/docs/REFERENCE.md)
