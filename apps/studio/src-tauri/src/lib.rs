use std::sync::Mutex;
use std::time::Instant;

pub mod commands;

pub struct StudioState {
    pub started: Instant,
    pub frames: Mutex<u64>,
    pub scene: Mutex<String>,
    pub objects: Mutex<u32>,
}

impl StudioState {
    pub fn new() -> Self {
        Self {
            started: Instant::now(),
            frames: Mutex::new(0),
            scene: Mutex::new(String::from("Untitled")),
            objects: Mutex::new(0),
        }
    }
}

impl Default for StudioState {
    fn default() -> Self {
        Self::new()
    }
}

pub fn run() {
    tauri::Builder::default()
        .manage(StudioState::new())
        .invoke_handler(tauri::generate_handler![
            commands::studio_info,
            commands::runtime_status,
            commands::report_frame,
            commands::read_text_file,
            commands::write_text_file,
            commands::list_project_files,
            commands::export_project,
            commands::path_exists
        ])
        .run(tauri::generate_context!())
        .expect("nie można uruchomić B2D Studio");
}
