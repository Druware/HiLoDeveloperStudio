[Web](http://example.com/a), [secure](https://example.com/b) and [mail](mailto:support@example.com) are safe.

[Uppercase scheme](HTTPS://EXAMPLE.COM/c) is safe too.

[Script](javascript:alert(1)) is not safe.

[Local file](file:///etc/passwd) is not safe.

[Other scheme](ftp://example.com/d) is not safe.

[Relative path](docs/readme.md) and [parent path](../up.md) are not safe.

[Fragment](#section-1) is not safe.

[Protocol-relative](//example.com/e) is not safe.
