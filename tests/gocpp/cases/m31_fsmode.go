// contributor: zenobiatranoss
package main

import (
	"fmt"
	"io/fs"
)

func main() {
	fmt.Println(uint32(fs.ModeDir), uint32(fs.ModeAppend), uint32(fs.ModeExclusive), uint32(fs.ModeTemporary), uint32(fs.ModeSymlink), uint32(fs.ModeDevice), uint32(fs.ModeNamedPipe), uint32(fs.ModeSocket), uint32(fs.ModeSetuid), uint32(fs.ModeSetgid), uint32(fs.ModeCharDevice), uint32(fs.ModeSticky), uint32(fs.ModeIrregular), uint32(fs.ModeType), uint32(fs.ModePerm))

	m := fs.ModeDir | 0755
	fmt.Println(m.IsDir(), m.IsRegular(), m.Perm(), m.Type() == fs.ModeDir, m.String())

	fmt.Println(fs.FileMode(0755).String(), fs.FileMode(0644).Perm(), fs.FileMode(0644).IsRegular())
	fmt.Println((fs.ModeSymlink | 0777).IsDir(), (fs.ModeDevice | fs.ModeCharDevice).IsRegular(), (fs.ModeDevice | fs.ModeCharDevice).Type() == (fs.ModeDevice | fs.ModeCharDevice))

	fmt.Println(fs.ModeDir.String(), fs.ModeSymlink.String(), fs.ModeDevice.String(), fs.ModeCharDevice.String(), fs.ModeNamedPipe.String(), fs.ModeSocket.String(), fs.ModeSetuid.String(), fs.ModeSetgid.String(), fs.ModeSticky.String(), fs.ModeIrregular.String())
}
