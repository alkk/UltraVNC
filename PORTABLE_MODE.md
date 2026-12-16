# NetXMS VNC Server Configuration Modes

## Overview

NetXMS VNC Server supports three deployment modes:

1. **Hybrid Mode (Default)** - User-specific configs with shared fallback
2. **Portable Mode** - Config stored in application folder
3. **Service Mode** - Uses shared system config by default

## Configuration Priority

### Application (nxvnc.exe)
1. **Command line**: `-config "path"` (highest priority)
2. **Portable mode**: If `nxvnc.portable` exists → use install folder
3. **User config**: `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini` for non-admin users when the file exists
4. **Shared config**: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini` (fallback)

### Service (nxvnc)
1. **Portable mode**: If `nxvnc.portable` exists → use install folder
2. **Shared config**: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini` (default)

## How to Enable Portable Mode

Create an empty file named `nxvnc.portable` in the NetXMS VNC Server application folder.

### Windows Command Line
```cmd
cd /d "C:\Path\To\NetXMS\VNC Server"
type nul > nxvnc.portable
```

### PowerShell
```powershell
cd "C:\Path\To\NetXMS\VNC Server"
New-Item -Path "nxvnc.portable" -ItemType File
```

### Manual Method
1. Navigate to the NetXMS VNC Server folder
2. Right-click → New → Text Document
3. Rename to `nxvnc.portable` (remove .txt extension)

## Configuration File Locations

### Hybrid Mode (Default)
**User-specific config** (when user creates personal settings):
- **Location**: `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini`
  - Example: `C:\Users\John\AppData\Local\NetXMS\VNC Server\nxvnc.ini`
- **Shared**: No (each user has their own)
- **Permissions**: No admin rights required
- **Editable**: Always (users control their own settings)

**Shared config** (fallback when no user config exists):
- **Location**: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`
- **Shared**: Yes (all users see same settings)
- **Permissions**: Requires administrator rights to modify
- **Editable**: Only for administrators

### Portable Mode
- **Location**: `[Application Folder]\nxvnc.ini`
- **Shared**: Yes (if service runs from same folder)
- **Permissions**: No admin rights required (if folder is writable)

## Use Cases

### Hybrid Mode (Default - Recommended for)
- ✅ **Multi-user systems**: Each user can have personalized settings
- ✅ **Enterprise deployments**: Shared config for default settings
- ✅ **Mixed environments**: Service uses shared, users can customize
- ✅ **Non-admin users**: Can create personal configs without admin rights
- ✅ **Flexible management**: Admins control defaults, users customize

**How users get personal configs:**
Users can copy the shared config to their LocalAppData and customize:
```cmd
mkdir "%LOCALAPPDATA%\NetXMS\VNC Server"
copy "C:\ProgramData\NetXMS\VNC Server\nxvnc.ini" "%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini"
```

### Portable Mode (Recommended for)
- ✅ USB drive installations
- ✅ Temporary/guest systems
- ✅ No admin rights available
- ✅ Self-contained deployments
- ✅ Testing and development
- ✅ Multiple parallel instances

## Creating User-Specific Configurations

To create a personal configuration (user-specific settings):

Create the folder, then either copy the shared config as a template:

```cmd
mkdir "%LOCALAPPDATA%\NetXMS\VNC Server"
copy "C:\ProgramData\NetXMS\VNC Server\nxvnc.ini" "%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini"
```

or start from an empty config instead:

```cmd
mkdir "%LOCALAPPDATA%\NetXMS\VNC Server"
echo. > "%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini"
```

Once created, the application will use the user-specific config and allow full editing without admin rights.

## Switching Modes

### From Hybrid to Portable
1. Create `nxvnc.portable` file
2. Copy config to application folder if needed
3. Restart NetXMS VNC Server

### From Portable to Hybrid
1. Delete `nxvnc.portable` file
2. Restart NetXMS VNC Server
3. Will use LocalAppData (user) or ProgramData (shared)

### From Shared to User-Specific
1. Copy shared config to `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini`
2. Restart NetXMS VNC Server
3. Modify settings (now saved to user config)

### From User-Specific to Shared
1. Delete `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini`
2. Restart NetXMS VNC Server
3. Will use shared ProgramData config

## Service Considerations

When running NetXMS VNC Server as a Windows Service:

- **Hybrid/Standard Mode**: Service always uses `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`
- **Portable Mode**: Service uses `[Install Folder]\nxvnc.ini`

**Important**: 
- Services cannot access user-specific configs in LocalAppData
- Service and user application may use different configs in hybrid mode
- For consistent behavior, use shared config or portable mode

⚠️ **Note**: Portable mode with service requires the install folder to be writable by the service account.

## Behavior Examples

### Scenario 1: Fresh Installation (No existing config)
**Mode**: Hybrid (Default)
1. Application starts
2. No portable marker, no user config, no shared config
3. An administrator can save settings to create `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`
4. Non-admin users: Read-only access to shared config
5. Service: Uses same shared config

**Config Used**:
- Application: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini` (read-only for non-admins)
- Service: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`

### Scenario 2: User Creates Personal Config
**Mode**: Hybrid with user customization
1. User copies shared config to `%LOCALAPPDATA%\NetXMS\VNC Server\`
2. Application now uses user config
3. User can modify settings without admin rights
4. Service continues using shared config

**Config Used**:
- Application: `C:\Users\{Username}\AppData\Local\NetXMS\VNC Server\nxvnc.ini` (editable)
- Service: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`

### Scenario 3: Portable Mode
**Mode**: Portable (self-contained)
1. Create `nxvnc.portable` file in install folder
2. Application uses `[Install Folder]\nxvnc.ini`
3. Service uses `[Install Folder]\nxvnc.ini`
4. Both use same config (fully synchronized)

**Config Used**:
- Application: `C:\Program Files\NetXMS\VNC Server\nxvnc.ini` (if folder writable)
- Service: `C:\Program Files\NetXMS\VNC Server\nxvnc.ini`

### Scenario 4: Multi-User System
**Mode**: Hybrid (each user customized)
1. Admin sets defaults in `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`
2. User A creates: `C:\Users\UserA\AppData\Local\NetXMS\VNC Server\nxvnc.ini`
3. User B creates: `C:\Users\UserB\AppData\Local\NetXMS\VNC Server\nxvnc.ini`
4. User C uses shared config (no personal config)
5. Service uses shared defaults

**Config Used**:
- Application (User A): `C:\Users\UserA\AppData\Local\NetXMS\VNC Server\nxvnc.ini` (editable)
- Application (User B): `C:\Users\UserB\AppData\Local\NetXMS\VNC Server\nxvnc.ini` (editable)
- Application (User C): `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini` (read-only)
- Service: `C:\ProgramData\NetXMS\VNC Server\nxvnc.ini`

### Scenario 5: USB Portable Installation
**Mode**: Portable on removable drive
1. Copy NetXMS VNC Server to `D:\PortableApps\NetXMS\VNC Server\`
2. Create `D:\PortableApps\NetXMS\VNC Server\nxvnc.portable`
3. All settings stored in `D:\PortableApps\NetXMS\VNC Server\nxvnc.ini`
4. No installation required, works on any PC

**Config Used**:
- Application: `D:\PortableApps\NetXMS\VNC Server\nxvnc.ini` (portable)
- Service: Not typically used in portable mode

## Example: Creating Portable Package

```cmd
REM Create portable package
xcopy /E /I "C:\Program Files\NetXMS\VNC Server" "D:\PortableApps\NetXMS\VNC Server"
cd /d "D:\PortableApps\NetXMS\VNC Server"
echo. > nxvnc.portable
```

Now the `D:\PortableApps\NetXMS\VNC Server` folder is fully self-contained and portable!

## Troubleshooting

**Config not found in portable mode?**
- Verify `nxvnc.portable` exists in the same folder as `nxvnc.exe`
- Check the config path in the About dialog

**Cannot save settings in portable mode?**
- Ensure the application folder has write permissions
- Run as administrator if the folder is in a protected location

**Service not using portable config?**
- Verify `nxvnc.portable` exists in the service executable folder
- Check that the service account can read the marker and the INI

**Settings not saving for non-admin user?**
- User is likely using shared config (read-only)
- Create personal config: `mkdir "%LOCALAPPDATA%\NetXMS\VNC Server" && copy "C:\ProgramData\NetXMS\VNC Server\nxvnc.ini" "%LOCALAPPDATA%\NetXMS\VNC Server\"`

## Quick Reference Table

| Mode | Marker File | Application Config | Service Config | Editable By |
|------|-------------|-------------------|----------------|-------------|
| **Hybrid (default)** | None | LocalAppData → ProgramData | ProgramData | User (LocalAppData)<br>Admin (ProgramData) |
| **Portable** | `nxvnc.portable` | Install Folder | Install Folder | Anyone (if folder writable) |
| **Command line** | Any | Custom path | ProgramData | Depends on path permissions |

### Config File Paths by Mode

```
Hybrid Mode:
  User:    C:\Users\{Username}\AppData\Local\NetXMS\VNC Server\nxvnc.ini
  Shared:  C:\ProgramData\NetXMS\VNC Server\nxvnc.ini
  
Portable Mode:
  Both:    {InstallFolder}\nxvnc.ini
  
Command Line:
  Application: {SpecifiedPath}
```
