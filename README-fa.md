# سورس VAY 0.22.0

پوشهٔ `VAY/` شامل سورس کامپایلر، نمونه‌ها، آزمون‌ها و مستندات است. پوشهٔ `Spindle/` شامل سورس نمونهٔ پخش‌کننده، دارایی‌ها، مجوزها و آزمون‌های مرورگر است.

| پسوند | کاربرد |
| --- | --- |
| `.vay` | برنامه و کامپوننت |
| `.vayc` | استایل |
| `.vays` | اسکریپت |
| `.vaya` | انیمیشن |
| `.vaylib` | مجموعهٔ کامپوننت‌ها |
| `.vayjslib` | کتابخانهٔ JavaScript |
| `.vayb` | باینری کامپایل‌شده |

پس از نصب Node.js 24، از پوشهٔ استخراج‌شده اجرا کنید.

```sh
cd VAY
npm ci
node cli.mjs --version
npm test
cd ../Spindle
node ../VAY/cli.mjs check spindle.vay --policy strict
node ../VAY/cli.mjs build spindle.vay --target web --policy strict
```

خروجی وب در `Spindle/dist/spindle.html` نوشته می‌شود. [راهنمای کامپایلر](VAY/README.md)، [جدول مهاجرت](VAY/docs/specification/VAY_PROJECT.md) و [راهنمای Spindle](Spindle/README-fa.md) روش ساخت، سازگاری و محدودیت میزبان‌های بومی را توضیح می‌دهند.
