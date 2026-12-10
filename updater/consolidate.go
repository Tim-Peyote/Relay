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
	// Only retire unedited copies after installing their packaged successors.
	for name, hashes := range map[string][]string{
		"Confusion.rly":             {"d74ee250c93bf46e5dd4959234281cbe18ae6d7ea4151dc606d0ce47b76ef0af", "d1c5a6e83dc13b6f11e8f9f3bb598df64872997d025d2133e0cddede9d2e34df", "1be4d6384a0a05ebf66f3c50335e25807de0a6d38ac00f6b78d3bb2b4f5e1376", "fd537650ec6f9f28dd7c49e6f6ad1f7204e8d956149897debddb1a9f03749ead", "0de163a70d7aa4bd4ae85c953753288489af5fcd055a4df337d9d77ab9dfbdd1", "8f3703189d55adcaeb3cdc8464ee6db2a57f99bfd1a319a7d770e3b5b5fa88a8"},
		"Flower in a Hurricane.rly": {"939b04d2938848034f0c789829405bbcdd9b82dd4d343fd8c29cee7f727cd631", "abd1c465ce819530aad88618850f7b5128b79ed39f788540961a1d35a48b04ae", "b3b2cae4c4818d8ca33630148f83022f8d0326e376bada16f31d15cc7ffd93fc", "28b97e1baf4c8bcf8cba73a6a70d52cbc6c3ef5d327e6506dacc05709266d931", "986a58d5983299923a01d061b02516a326fc0f4508ba7ebf1d3500c51d0cae41", "ab010d780d8927395fe8f685767cd4bd20523ed0a744474e60e678b43e44d1c5"},
		"Control.rly":               {"1df33fc1d723a53b8a797c3ef80409984037baa4f6b9a33d6a78aed7e7122c04", "50e398cce9715d959d6699fb1fc3d2798cb07d83daaabf8cea83d4bf13256ae1", "07b2a2a4319e7157b3a72cd52fd3d5ec42af81bb9c2966f316ce3f147ae9a254", "b9ca8ccd072571377792b78d488340791ecd11a020b8f81a2cc11f57f280ba2f", "f482e44aa25843d622c89b962d0e193e4d5ba8942244ba6eecfe9dea2e2da1de", "18d791d20b61763c662c01a7be08ab791451785462e68d352095e7f2c8c21f1d"},
		"Show Me Love.rly":          {"c3a384bfcc3992d8c3680afc2fc3e79ec13c5636331263055e9c6acd3c7321d8", "9ae9c1e844f1b05a9e22e88a11e75f3bf63375aa98f48b0efe9d74ad0242a32f", "e8c0a9f1a10fd45acf587d397ecebe89b1c147dfd411a046d94d13a3c05c9223", "067fd188d7c90a08f47700f78cdac88a981a0660564744899a5ebc3e163c7948", "aa6b8ee7278158b8e46237f46d2407a07d0287219c48efb0d0d0550709f64f6b", "e78210701fa39911650ea199f2734feeccd2e40e6e6306eecd54a31113981309", "2eccfde4c682d853e2fc743219f9cce9c2a68cdda6bcb8ff5e63a3bb0e77e771", "454ba8594db6d524d913acb85b1fec42791cf5f59226b45edae6a5e837d7cd65", "cbade2d99db31335e4a98145849481681d22f1eb2b95e24253bdc2d93669b13e"},
		"The Logical Song.rly":      {"9c4c42aab17b2ba2ef490bb986635d51433c1d0d40b4c3edeccd1423e5983e20", "2ff351ae7536d837424581de392f4676148af50f86b7f8450f07669080768ede", "6fafb6819d6551eece1b8a568b3517e42868500f32fff12eca091ac39b3f3c5d", "b860bb79abc47cc5b7a90d44ec59fe4508f6b2651664aed10197ade67b9d75ef", "017591f1796c31fc3e8173d1623c0f7cb232e456cb93a3ff97934870b9d7ab00", "e533c96421c613c8fb1e1420499177dd7dad0b4888f29acf691ff6cdc0776921", "fe35bffc8ca88f144587f491e5d01de79e9421856801200a923a874e919c1bd9", "4746c334528347d39134a22a39ead2fb9192ef22562b8f00f482c0b6ff1b8865"},
	} {
		if name == "Flower in a Hurricane.rly" {
			for _, dir := range []string{filepath.Join("projects", "demos"), filepath.Join("factory", "sessions")} {
				if err := removeFactoryFiles(dir, map[string][]string{name: hashes}); err != nil {
					return err
				}
			}
			continue
		}
		st, err := os.Stat(filepath.Join("factory", "sessions", name))
		if os.IsNotExist(err) {
			continue
		}
		if err != nil {
			return err
		}
		if st.Mode().IsRegular() {
			if err := removeFactoryFiles(filepath.Join("projects", "demos"), map[string][]string{name: hashes}); err != nil {
				return err
			}
		}
	}
	if err := removeFactoryFiles(filepath.Join("factory", "templates"), map[string][]string{
		"Big Beat.rlt":      {"c784288534254d3a37a40b51cb123d2dcd64847ef1226500b805b20877df50e4"},
		"Drum and Bass.rlt": {"e1269c12ed9b28b8d1de0eff0b5ede85c8ceacd952645026639007c8ce98f901"},
		"Liquid DnB.rlt":    {"aad9e59c52219d0d3a5c70a52c5bed7d3d74153f457cf3785fb77fdad4732e29"},
	}); err != nil {
		return err
	}
	return removeFactoryFiles(filepath.Join("factory", "demos"), map[string][]string{
		"redline-ritual.rly": {
			"276204c35001adf70f581d9e79ed7b66463eb34243c91d67a598a075f091c66c",
			"9b337d279fbe1f69ff260ce9a0dcc0f8f1e067032c47f825dbcfc1a21bf8649e",
			"9d6da03e04aa553f09dda7f1e35abbbcf81ea62dedaab0037f1296cf2f686b1f",
			"a06ad1b97ef4b1aee11123e2d672d09670f7efe053587833946c3f0b13c74853",
			"bd8c553aa21444cd2076795b3c45cbc37a1c9ae8efb8bb027a0e72509c36e6a6",
			"e4caedc5708950ad103f3897ceb219a9f1faaf7d7dcd506e911791a89ba68eaf",
			"fd61b1e32bd073302c35ee7120c1377cf4d1ad0cc46483a2192da701f9fe1a0e",
		},
		"last-lift.rly": {
			"1743a590571bc63acfff3bf97e92b5ae17fecff232cd836b1b1925a64591d43b",
			"77e6a6a27e7c121c1039edbe23432e86807ab8adbf14938b7643aa9bf67c49e0",
			"ac8b085fc6bf993d71cf0a900f3755252ce4bdc2fd5ea9e253a43cececb8fae4",
			"c962e6beb6e9d7f531d34ad9836f38f8cccb63406eeb2e30bb42a3da86e750e5",
			"f11f79aa20609063751c0cb47aeb486052cec98e1df24e527e6e95f0d616d3d2",
			"f4a3d3116dc370b690d780fbbe350838694e7152b35e3ee4c2cdc3095574719c",
		},
		"full-beam.rly": {
			"193cc2d365662a1d3f0d6539ac206d30a4eb0fef7c0e996c3b933a4a25ba8e0b",
			"426d1d66f33ee292a39bc9e62ab92ac50bf35150958d0741e8afdb981fcc1392",
			"8893617b1787a48d8f11487b52f6473d687942be019fa9b121daf4ba008390c5",
			"bcd3648ed6113a1b2295ddae639c692e311aa68fce03625d5876af70a4683c7d",
		},
		"shed-skin.rly": {
			"3fef0ed4f3560d704c8fb8a2a59690f608076ffbaeb027d03645aa9ccbd69769",
		},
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
