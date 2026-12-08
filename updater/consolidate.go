package main

import (
	"crypto/sha256"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
)

// At this point the running application has acknowledged a successful boot and
// closed its audio and sample handles. The confirmed stage stays bootable until
// the last rename. Older launchers select it using their embedded base version.
func consolidate() error {
	tag := readTag("active")
	if tag != buildTag || !validRuntime(tag) {
		return nil
	}
	stage := filepath.Join(store, tag)
	abs, err := filepath.Abs(stage)
	if err != nil || os.Getenv("RELAY_RUNTIME") != abs {
		return err
	}
	guard, err := lock("install.lock")
	if err != nil {
		return err
	}
	defer guard.Close()
	if readTag("active") != tag {
		return nil
	}
	// Keep update temporaries inside the private store even after power loss.
	tmp, err := os.MkdirTemp(store, "work-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(tmp)
	next := filepath.Join(tmp, "next")
	installFile := func(name string) error {
		src := filepath.Join(stage, name)
		if err := os.Link(src, next); err != nil {
			if err := copyRuntimeFile(src, next); err != nil {
				return err
			}
		}
		if err := os.Rename(next, name); err != nil {
			return err
		}
		// POSIX rename can leave both links when a retry sees the same inode.
		os.Remove(next)
		return syncDir(filepath.Dir(name))
	}
	err = filepath.WalkDir(stage, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		n, err := filepath.Rel(stage, p)
		if err != nil {
			return err
		}
		if n == "." {
			return nil
		}
		if d.IsDir() {
			if !managed(n + "/") {
				return filepath.SkipDir
			}
			if err := os.Mkdir(n, 0755); err != nil && !os.IsExist(err) {
				return err
			}
			s, err := os.Lstat(n)
			if err != nil {
				return err
			}
			if !s.IsDir() {
				return fmt.Errorf("invalid runtime directory %s", n)
			}
			return syncDir(filepath.Dir(n))
		}
		if !managed(n) || n == "release.id" || n == "relay-update" {
			return nil
		}
		if !d.Type().IsRegular() {
			return fmt.Errorf("invalid runtime file %s", n)
		}
		return installFile(n)
	})
	if err != nil {
		return err
	}
	if err := removeRetiredContent(); err != nil {
		return err
	}
	for _, n := range []string{"release.id", "relay-update"} {
		if err := installFile(n); err != nil {
			return err
		}
	}
	// From here the base launcher and all base assets are at the confirmed tag.
	if err := os.Remove(filepath.Join(store, "active")); err != nil {
		return err
	}
	if err := syncDir(store); err != nil {
		return err
	}
	_ = os.RemoveAll(tmp)
	cleanup("")
	return nil
}

// Only retire known factory bytes. An edited copy, or a program in the user
// library with the same name, can still be opened after the update.
func removeRetiredContent() error {
	if err := removeFactoryFiles(filepath.Join("factory", "templates"), map[string][]string{
		"Big Beat.rlt":      {"c784288534254d3a37a40b51cb123d2dcd64847ef1226500b805b20877df50e4"},
		"Drum and Bass.rlt": {"e1269c12ed9b28b8d1de0eff0b5ede85c8ceacd952645026639007c8ce98f901"},
		"Liquid DnB.rlt":    {"aad9e59c52219d0d3a5c70a52c5bed7d3d74153f457cf3785fb77fdad4732e29"},
	}); err != nil {
		return err
	}
	return removeFactoryFiles(filepath.Join("factory", "demos"), map[string][]string{
		"afterimage-fm.rly": {
			"adb2a7dedcfc4ea41185bbdf1d6a7954fa5523ab82b6c8ac50c56d598f106ed3",
			"cdb93c4afa0d804ad8f6bde71d10d42e2c69df4b5ed76eda4290e749cea0a273",
			"ff5e0af848429ae7fa52b3a680f3a295d6fc4797a3e805235ea4f5c1ff0abea6",
		},
		"iron-matinee.rly": {
			"68f09c5fe3fd3a1c674685a4d80ce65396ff67c119a2fca49520ffe90ef0fc1f",
			"e814910b69140d01d97c10d5177cf160fecfac669deda6bfec9237e5fc442c0d",
			"fbd7ad48496d842e196a2d6e54d3dc26d9324483c6405aa8527e223f5854e388",
		},
		"glass-canopy.rly": {
			"05b33b51f842196cd2611590103ca1cfa10853510f0d45559084fdac10e95c23",
			"10a01ef1dfa03738c039d94f73003e65b030b66477bd069858da22571ced103f",
			"2106ad98e5874fc323f09659173505168337425be5504959c7ae902c27dba377",
			"ff76c109042be4a9443fb2f59c2eaa050c43c8f6a6d1b28b53af7cf30669130c",
		},
		"latchkey.rly": {
			"67bd9ca208cfc7257588c06bea3fbe4983cbdedc5d8ac2ccdabd925d684462d0",
			"b13ce06f5238ffa8570ab2570f9b06b63f3116f1156219f37a49b4dde2fbc819",
			"d98766bb503e5d1300c7898003fdd1db0b7c8f7db5cfa4403a0dc11e01b97fb5",
		},
	})
}

func removeFactoryFiles(dir string, retired map[string][]string) error {
	info, err := os.Lstat(dir)
	if os.IsNotExist(err) || (err == nil && !info.IsDir()) {
		return nil
	}
	if err != nil {
		return err
	}
	for name, hashes := range retired {
		path := filepath.Join(dir, name)
		info, err := os.Lstat(path)
		if os.IsNotExist(err) {
			continue
		}
		if err != nil {
			return err
		}
		if !info.Mode().IsRegular() {
			continue
		}
		file, err := os.Open(path)
		if err != nil {
			return err
		}
		sum := sha256.New()
		_, err = io.Copy(sum, file)
		closeErr := file.Close()
		if err != nil {
			return err
		}
		if closeErr != nil {
			return closeErr
		}
		got := fmt.Sprintf("%x", sum.Sum(nil))
		for _, hash := range hashes {
			if hash == got {
				if err := os.Remove(path); err != nil {
					return err
				}
				break
			}
		}
	}
	return syncDir(dir)
}

func copyRuntimeFile(src, dst string) error {
	r, err := os.Open(src)
	if err != nil {
		return err
	}
	defer r.Close()
	mode := os.FileMode(0644)
	switch filepath.Base(src) {
	case "relay", "relay-update":
		mode = 0755
	}
	f, err := os.OpenFile(dst, os.O_CREATE|os.O_EXCL|os.O_WRONLY, mode)
	if err != nil {
		return err
	}
	_, err = io.Copy(f, r)
	if err == nil {
		err = f.Sync()
	}
	closeErr := f.Close()
	if err != nil {
		return err
	}
	return closeErr
}

func usablePending() string {
	tag := readTag("pending")
	p, _ := parseTag(tag)
	base, _ := parseTag(buildTag)
	if tag != "" && p.newer(base) && validRuntime(tag) {
		return tag
	}
	if tag != "" {
		_ = os.Remove(filepath.Join(store, "pending"))
	}
	return ""
}
