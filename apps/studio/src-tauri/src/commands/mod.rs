use crate::StudioState;
use serde::{Deserialize, Serialize};
use std::fs;
use std::path::{Path, PathBuf};

#[derive(Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct StudioInfo {
    pub name: String,
    pub version: String,
    pub engine: String,
    pub platform: String,
    pub arch: String,
}

#[derive(Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct RuntimeStatus {
    pub scene: String,
    pub objects: u32,
    pub frames: u64,
    pub fps: f32,
    pub elapsed_ms: u64,
}

#[derive(Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct FileEntry {
    pub path: String,
    pub bytes: u64,
}

#[derive(Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct ExportOutcome {
    pub target: String,
    pub artifact: String,
    pub bytes: u64,
    pub stages: Vec<String>,
    pub warnings: Vec<String>,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ExportRequest {
    pub target: String,
    pub output: String,
    pub resolution: String,
    pub compress: bool,
}


fn platform_name() -> &'static str {
    std::env::consts::OS
}

fn validate_path(path: &str) -> Result<PathBuf, String> {
    if path.trim().is_empty() {
        return Err(String::from("ścieżka jest pusta"));
    }
    if path.contains('\0') {
        return Err(String::from("ścieżka zawiera niedozwolone znaki"));
    }
    Ok(PathBuf::from(path))
}

#[tauri::command]
pub fn studio_info() -> StudioInfo {
        StudioInfo {
            name: String::from("B2D Studio"),
            version: String::from(env!("CARGO_PKG_VERSION")),
            engine: String::from("B2D Engine 2D"),
            platform: String::from(platform_name()),
            arch: String::from(std::env::consts::ARCH),
        }
    }

#[tauri::command]
pub fn runtime_status(state: tauri::State<'_, StudioState>) -> RuntimeStatus {
        let elapsed = state.started.elapsed();
        let frames = *state.frames.lock().unwrap();
        let seconds = elapsed.as_secs_f32().max(0.001);
        RuntimeStatus {
            scene: state.scene.lock().unwrap().clone(),
            objects: *state.objects.lock().unwrap(),
            frames,
            fps: frames as f32 / seconds,
            elapsed_ms: elapsed.as_millis() as u64,
        }
    }

#[tauri::command]
pub fn report_frame(state: tauri::State<'_, StudioState>, objects: u32, scene: String) -> u64 {
        *state.objects.lock().unwrap() = objects;
        *state.scene.lock().unwrap() = scene;
        let mut frames = state.frames.lock().unwrap();
        *frames += 1;
        *frames
    }

#[tauri::command]
pub fn read_text_file(path: String) -> Result<String, String> {
        let target = validate_path(&path)?;
        fs::read_to_string(&target).map_err(|error| format!("nie można odczytać {}: {error}", target.display()))
    }

#[tauri::command]
pub fn write_text_file(path: String, contents: String) -> Result<(), String> {
        let target = validate_path(&path)?;
        if let Some(parent) = target.parent() {
            fs::create_dir_all(parent).map_err(|error| format!("nie można utworzyć katalogu: {error}"))?;
        }
        fs::write(&target, contents).map_err(|error| format!("nie można zapisać {}: {error}", target.display()))
    }

    fn collect(root: &Path, current: &Path, output: &mut Vec<FileEntry>, depth: usize) -> Result<(), String> {
        if depth > 12 || output.len() > 5000 {
            return Ok(());
        }
        let entries = fs::read_dir(current).map_err(|error| format!("nie można odczytać katalogu: {error}"))?;
        for entry in entries.flatten() {
            let path = entry.path();
            let name = entry.file_name().to_string_lossy().to_string();
            if name.starts_with('.') || name == "node_modules" || name == "target" {
                continue;
            }
            if path.is_dir() {
                collect(root, &path, output, depth + 1)?;
            } else if let Ok(metadata) = entry.metadata() {
                let relative = path
                    .strip_prefix(root)
                    .unwrap_or(&path)
                    .to_string_lossy()
                    .replace('\\', "/");
                output.push(FileEntry {
                    path: relative,
                    bytes: metadata.len(),
                });
            }
        }
        Ok(())
    }

#[tauri::command]
pub fn list_project_files(root: String) -> Result<Vec<FileEntry>, String> {
        let base = validate_path(&root)?;
        if !base.is_dir() {
            return Err(format!("{} nie jest katalogiem", base.display()));
        }
        let mut output = Vec::new();
        collect(&base, &base, &mut output, 0)?;
        output.sort_by(|left, right| left.path.cmp(&right.path));
        Ok(output)
    }

    fn stage_list(target: &str) -> Vec<String> {
        let mut stages = vec![
            String::from("collect"),
            String::from("validate"),
            String::from("cook-assets"),
            String::from("compile"),
            String::from("link"),
        ];
        match target {
            "windows" => stages.push(String::from("package-exe")),
            "linux" => stages.push(String::from("package-appimage")),
            "macos" => stages.push(String::from("package-app")),
            "android" => stages.push(String::from("package-apk")),
            "ios" => stages.push(String::from("package-ipa")),
            "wasm" => stages.push(String::from("package-wasm")),
            _ => stages.push(String::from("package-web")),
        }
        stages.push(String::from("sign"));
        stages
    }

#[tauri::command]
pub fn export_project(request: ExportRequest) -> Result<ExportOutcome, String> {
        let output = validate_path(&request.output)?;
        if let Some(parent) = output.parent() {
            fs::create_dir_all(parent).map_err(|error| format!("nie można utworzyć katalogu: {error}"))?;
        }
        let mut warnings = Vec::new();
        if request.resolution.trim().is_empty() {
            warnings.push(String::from("brak rozdzielczości docelowej — użyto 1280x720"));
        }
        if request.target == "ios" && !request.compress {
            warnings.push(String::from("iOS wymaga kompresji zasobów — wymuszono kompresję"));
        }
        let payload = serde_json::json!({
            "target": request.target,
            "resolution": if request.resolution.trim().is_empty() { String::from("1280x720") } else { request.resolution.clone() },
            "compress": request.compress || request.target == "ios",
            "engine": "b2d-2d",
            "version": env!("CARGO_PKG_VERSION"),
        });
        let text = serde_json::to_string_pretty(&payload).map_err(|error| error.to_string())?;
        fs::write(&output, &text).map_err(|error| format!("nie można zapisać manifestu: {error}"))?;
        let bytes = fs::metadata(&output).map(|meta| meta.len()).unwrap_or(0);
        Ok(ExportOutcome {
            target: request.target.clone(),
            artifact: output.to_string_lossy().to_string(),
            bytes,
            stages: stage_list(&request.target),
            warnings,
        })
    }

#[tauri::command]
pub fn path_exists(path: String) -> Result<bool, String> {
    let target = validate_path(&path)?;
    Ok(target.exists())
}

