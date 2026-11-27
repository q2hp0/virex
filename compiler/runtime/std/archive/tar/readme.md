# archive/tar

status: supported subset.

what works:
- `tar.NewReader(r)` and `tar.NewWriter(w)` over supported concrete io handles
- `(*tar.Reader).Next()` and `(*tar.Reader).Read([]byte)`
- `(*tar.Writer).WriteHeader(*tar.Header)`, `Write([]byte)`, `Close()`, `Flush()`
- `tar.Header` fields: `Name`, `Linkname`, `Size`, `Mode`, `ModTime`, `Typeflag`, `Uname`, `Gname`
- typeflag constants: `TypeReg`, `TypeRegA`, `TypeLink`, `TypeSymlink`, `TypeChar`, `TypeBlock`, `TypeDir`, `TypeFifo`, `TypeCont`, `TypeXHeader`, `TypeXGlobalHeader`, `TypeGNULongName`, `TypeGNULongLink`
- error sentinels: `ErrHeader`, `ErrWriteTooLong`, `ErrFieldTooLong`, `ErrWriteAfterClose`

deviations/limits:
- subset implementation, not full go archive/tar
- reader eagerly reads source into memory in the current runtime helper
- ustar/basic header layout; no full pax/gnu extended metadata support
- `FileInfoHeader`, `Format`, `Header.FileInfo`, checksum/format validation, and many advanced fields/apis are not supported yet
