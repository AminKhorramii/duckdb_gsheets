# Testing Guide for WASM-Enabled duckdb_gsheets

## Prerequisites

1. **OAuth Token from Google**
   - Go to https://developers.google.com/oauthplayground/
   - Select "Google Sheets API v4" → `https://www.googleapis.com/auth/spreadsheets`
   - Click "Authorize APIs"
   - Click "Exchange authorization code for tokens"
   - Copy the `access_token` (starts with `ya29.`)
   - Token expires in 1 hour

2. **Test Google Sheet**
   - Create a simple test sheet: https://sheets.google.com
   - Share it so it's accessible with your Google account
   - Copy the Sheet ID from URL: `https://docs.google.com/spreadsheets/d/{SHEET_ID}/edit`

---

## Test 1: Native Build (Baseline)

Verify the extension works natively before testing WASM.

```bash
# Build if not already done
make

# Start DuckDB
./build/release/duckdb

# Load extension
LOAD 'build/release/extension/gsheets/gsheets.duckdb_extension';

# Test access_token provider
CREATE SECRET (
  TYPE gsheet,
  PROVIDER access_token,
  TOKEN 'ya29.YOUR_TOKEN_HERE'
);

# Read a sheet
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');

# Test COPY TO (writes data back)
CREATE TABLE test_data AS SELECT 'Hello' as message, 42 as number;
COPY test_data TO 'https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID' WITH (SHEET 'TestSheet');
```

**Expected Results:**
- ✅ Extension loads without errors
- ✅ Secret created successfully
- ✅ Data from Google Sheet appears
- ✅ COPY TO writes data back to sheet

**Test OAuth (native only):**
```sql
-- This opens a browser and prompts for token input
CREATE SECRET (TYPE gsheet, PROVIDER oauth);
```

**Expected:** Browser opens to Google OAuth consent screen

---

## Test 2: WASM Build

Build the extension for WASM/Emscripten.

```bash
# Run the build script
./build_wasm.sh
```

**Expected Output:**
```
🔧 Building duckdb_gsheets for WASM/Emscripten
📦 Activating Emscripten SDK...
📁 Creating WASM build directory...
⚙️  Configuring with emcmake...
🔨 Building with Ninja...
✅ Build complete!
📦 Output:
-rw-r--r--  1 user  staff   XXX MB ... gsheets.duckdb_extension.wasm
```

**Check for errors:**
```bash
# Should show no errors related to OpenSSL or WASM incompatibilities
grep -i "error" build/wasm/build.log
```

**Common Build Errors:**

| Error | Cause | Fix |
|-------|-------|-----|
| `OpenSSL not found` | CMakeLists.txt not guarded | Check `if(NOT EMSCRIPTEN)` guard |
| `SSL_library_init undefined` | Unguarded OpenSSL code | Check `#ifndef EMSCRIPTEN` guards |
| `ifstream not available` | Unguarded file I/O | Guard with `#ifndef EMSCRIPTEN` |

---

## Test 3: Local WASM Hosting

Host the WASM extension locally for testing.

```bash
# Terminal 1: Start the extension server
./host_wasm_extension.sh

# You should see:
# 🚀 Starting HTTP server on http://localhost:9090
# Starting server at http://localhost:9090
```

**Verify hosting:**
```bash
# Terminal 2: Check extension is accessible
curl -I http://localhost:9090/v1.3.2/wasm_eh/gsheets.duckdb_extension.wasm

# Should return:
# HTTP/1.0 200 OK
# Access-Control-Allow-Origin: *
```

---

## Test 4: DuckDB Shell (shell.duckdb.org)

Open https://shell.duckdb.org in Chrome/Firefox/Safari.

### Test 4a: Extension Installation

```sql
-- Install from local server
INSTALL gsheets FROM 'http://localhost:9090';

-- Load the extension
LOAD gsheets;
```

**Expected:**
- ✅ Extension installs without CORS errors
- ✅ Extension loads successfully
- ✅ No console errors in browser DevTools

**If you see CORS errors:**
- Check the hosting script is running
- Check browser console for specific error
- Verify CORS headers: `Access-Control-Allow-Origin: *`

### Test 4b: Auth (access_token only)

```sql
-- Create secret with OAuth token
CREATE SECRET (
  TYPE gsheet,
  PROVIDER access_token,
  TOKEN 'ya29.a0AfB_byC...'  -- Your actual token
);

-- Verify secret was created
SELECT * FROM duckdb_secrets();
```

**Expected:**
- ✅ Secret created successfully
- ✅ Token is redacted in output

### Test 4c: Read from Google Sheets

```sql
-- Read entire sheet
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');

-- Read specific sheet and range
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID', 'Sheet1', 'A1:C10');
```

**Expected:**
- ✅ Data appears from your Google Sheet
- ✅ Correct column names and types
- ✅ No CORS errors

**If read fails:**
- Check token hasn't expired (OAuth Playground tokens last 1 hour)
- Check Sheet ID is correct
- Check sheet is shared with the Google account that authorized the token
- Check browser console for errors

### Test 4d: Write to Google Sheets (COPY TO)

```sql
-- Create test data
CREATE TABLE test_write AS
  SELECT 'WASM Test' as message,
         current_timestamp as timestamp,
         42 as answer;

-- Write to Google Sheets
COPY test_write TO 'https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID'
  WITH (SHEET 'WASMTest');
```

**Expected:**
- ✅ Command completes successfully
- ✅ New sheet "WASMTest" appears in Google Sheets
- ✅ Data is written correctly

**If write fails:**
- Check if POST/PUT requests are working
- Check browser Network tab for failed requests
- Check Google Sheets API quota

### Test 4e: WASM-Specific Features

**Test OAuth throws error:**
```sql
CREATE SECRET (TYPE gsheet, PROVIDER oauth);
```

**Expected Error:**
```
IOException: OAuth interactive flow is not available in WASM.
Use: CREATE SECRET (TYPE gsheet, PROVIDER access_token, TOKEN 'ya29...')
```

**Test key file throws error:**
```sql
CREATE SECRET (TYPE gsheet, PROVIDER key_file, FILEPATH '/path/to/key.json');
```

**Expected Error:**
```
IOException: Service account key files are not supported in WASM.
Use: CREATE SECRET (TYPE gsheet, PROVIDER access_token, TOKEN 'ya29...')
```

---

## Test 5: Large Dataset

Test with a larger sheet to verify performance.

```sql
-- Read large sheet (10k+ rows)
SELECT COUNT(*) FROM read_gsheet('https://docs.google.com/spreadsheets/d/LARGE_SHEET_ID');

-- Write large dataset
CREATE TABLE large_test AS
  SELECT i as id,
         'Row ' || i as name,
         random() as value
  FROM range(10000) t(i);

COPY large_test TO 'https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID'
  WITH (SHEET 'LargeTest');
```

**Expected:**
- ✅ Read completes within reasonable time
- ✅ Write completes (may take longer for 10k rows)
- ✅ No timeout errors

---

## Test 6: OpenSheet Integration

If you have OpenSheet running:

### Update config:
```typescript
// src/lib/duckdb/config.ts
export const duckDBConfig = {
  REQUIRED_EXTENSIONS: ["json", "parquet", "gsheets"],
  CUSTOM_EXTENSION_REPO: "http://localhost:9090",
};
```

### Test in OpenSheet:
1. Connect to Google (OAuth flow happens in OpenSheet)
2. Extension should auto-install
3. Token should sync automatically
4. Try queries:

```sql
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');
```

**Expected:**
- ✅ Extension loads automatically
- ✅ Token syncs from googleSheetsStore
- ✅ Queries work seamlessly

---

## Test 7: Error Handling

### Expired Token
```sql
CREATE SECRET (TYPE gsheet, PROVIDER access_token, TOKEN 'ya29.expired_token');
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');
```

**Expected:** Clear error about invalid or expired credentials

### Invalid Sheet ID
```sql
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/INVALID_ID');
```

**Expected:** Error about sheet not found

### No Authentication
```sql
-- Drop secret
DROP SECRET IF EXISTS gsheet_secret;

-- Try to read
SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');
```

**Expected:** Error about missing authentication

---

## Browser Compatibility

Test in multiple browsers:

| Browser | Version | Expected Result |
|---------|---------|-----------------|
| Chrome | Latest | ✅ Full support |
| Firefox | Latest | ✅ Full support |
| Safari | Latest | ✅ Full support |
| Edge | Latest | ✅ Full support |

**Check in each browser:**
- Extension loads
- CORS works
- Fetch/XMLHttpRequest works
- No console errors

---

## Performance Benchmarks

Record these metrics for comparison:

```sql
.timer on

-- Small read (100 rows)
SELECT COUNT(*) FROM read_gsheet('...');

-- Medium read (1000 rows)
SELECT COUNT(*) FROM read_gsheet('...');

-- Large read (10000 rows)
SELECT COUNT(*) FROM read_gsheet('...');

-- Write 100 rows
COPY (SELECT * FROM range(100)) TO '...' WITH (SHEET 'PerfTest');
```

**Typical benchmarks:**
- Small read: < 1 second
- Medium read: 1-3 seconds
- Large read: 5-10 seconds
- Write 100 rows: 2-5 seconds

---

## Debugging

### Check browser console
```javascript
// Open DevTools (F12)
// Check for errors in Console tab
// Check network requests in Network tab
```

### Check WASM loading
```sql
-- See loaded extensions
SELECT * FROM duckdb_extensions();
```

### Check secrets
```sql
-- List all secrets
SELECT * FROM duckdb_secrets();

-- Check specific secret
DESCRIBE SECRET gsheet_secret;
```

### Enable verbose HTTP logging
```sql
-- Set this before making requests (if supported)
SET http_debug = true;
```

---

## Success Criteria

All tests pass if:
- ✅ Native build works (Test 1)
- ✅ WASM build completes without errors (Test 2)
- ✅ Extension loads in browser (Test 3, 4a)
- ✅ OAuth tokens work (Test 4b)
- ✅ Can read from Google Sheets (Test 4c)
- ✅ Can write to Google Sheets (Test 4d)
- ✅ Clear error messages for WASM-incompatible features (Test 4e)
- ✅ Works in all major browsers (Test 7)
- ✅ Performance is acceptable (Test 6)

---

## Next Steps After Testing

If all tests pass:
1. ✅ Commit changes to branch `wasm-support-complete`
2. ✅ Push to your fork: `AminKhorramii/duckdb_gsheets`
3. ✅ Create PR to `evidence-dev/duckdb_gsheets`
4. ✅ Reference issue #35 in PR description
5. ✅ Include test results in PR

If tests fail:
1. Document the failure
2. Check error messages
3. Review code changes
4. Fix and rebuild
5. Retest
