package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/xml"
	"errors"
	"fmt"
	"io"
	"net/http"
	"strings"
)

const releasePage = "https://github.com/Tim-Peyote/Relay/releases"

// Public release pages and downloads remain accessible when the unauthenticated
// REST quota is exhausted by other devices on the same internet connection.
func webOffer(ctx context.Context, c *http.Client, current, platform string) (offer, error) {
	cur, ok := parseTag(current)
	if !ok || suffixes[platform] == "" {
		return offer{}, errors.New("unknown local release")
	}
	var tag string
	if cur.alpha == 100000 {
		// The Atom feed can consist entirely of previews. Follow GitHub's
		// stable release link even if it is older than every entry in the feed.
		req, err := http.NewRequestWithContext(ctx, http.MethodHead, releasePage+"/latest", nil)
		if err != nil {
			return offer{}, err
		}
		resp, err := c.Do(req)
		if err != nil {
			return offer{}, err
		}
		resp.Body.Close()
		if resp.StatusCode != http.StatusOK {
			return offer{}, fmt.Errorf("stable release HTTP %d", resp.StatusCode)
		}
		tag, ok = strings.CutPrefix(resp.Request.URL.String(), releasePage+"/tag/")
		v, valid := parseTag(tag)
		if !ok || !valid || v.alpha != 100000 {
			return offer{}, errors.New("invalid stable release link")
		}
		if !v.newer(cur) {
			return offer{}, nil
		}
	} else {
		body, err := get(ctx, c, releasePage+".atom")
		if err != nil {
			return offer{}, err
		}
		defer body.Close()
		var feed struct {
			XMLName xml.Name `xml:"http://www.w3.org/2005/Atom feed"`
			Entries []struct {
				Link []struct {
					Href string `xml:"href,attr"`
					Rel  string `xml:"rel,attr"`
				} `xml:"link"`
			} `xml:"entry"`
		}
		if err = xml.NewDecoder(io.LimitReader(body, 2<<20)).Decode(&feed); err != nil {
			return offer{}, err
		}
		best := cur
		seen := false
		for _, entry := range feed.Entries {
			for _, link := range entry.Link {
				candidate, matched := strings.CutPrefix(link.Href, releasePage+"/tag/")
				v, valid := parseTag(candidate)
				if matched && valid && link.Rel == "alternate" {
					seen = true
					if v.newer(best) {
						tag, best = candidate, v
					}
				}
			}
		}
		if !seen {
			return offer{}, errors.New("no Relay releases in feed")
		}
		if tag == "" {
			return offer{}, nil
		}
	}
	v, _ := parseTag(tag)
	filename := assetName(v, platform)
	sums, err := get(ctx, c, downloadBase+tag+"/SHA256SUMS.txt")
	if err != nil {
		return offer{}, err
	}
	defer sums.Close()
	data, err := io.ReadAll(io.LimitReader(sums, 32769))
	if err != nil || len(data) > 32768 {
		return offer{}, errors.New("invalid release checksums")
	}
	var digest string
	for _, line := range strings.Split(string(data), "\n") {
		p := strings.Fields(line)
		if len(p) != 2 || strings.TrimPrefix(p[1], "*") != filename {
			continue
		}
		raw, err := hex.DecodeString(p[0])
		if digest != "" || err != nil || len(raw) != sha256.Size {
			return offer{}, errors.New("invalid package checksum")
		}
		digest = "sha256:" + hex.EncodeToString(raw)
	}
	if digest == "" {
		return offer{}, errors.New("missing package checksum")
	}
	result := offer{tag: tag, asset: asset{Name: filename, Digest: digest}}
	req, err := http.NewRequestWithContext(ctx, http.MethodHead, downloadURL(result), nil)
	if err != nil {
		return offer{}, err
	}
	resp, err := c.Do(req)
	if err != nil {
		return offer{}, err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK || resp.ContentLength < 1 || resp.ContentLength > maxArchive {
		return offer{}, errors.New("invalid package length")
	}
	result.asset.Size = resp.ContentLength
	return result, nil
}
