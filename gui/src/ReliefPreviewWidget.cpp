#include "ReliefPreviewWidget.h"

#include "Look.h"

#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkNew.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkSTLReader.h>

ReliefPreviewWidget::ReliefPreviewWidget(QWidget *parent) : QVTKOpenGLNativeWidget(parent) {
    vtkNew<vtkGenericOpenGLRenderWindow> window;
    setRenderWindow(window);

    renderer_ = vtkSmartPointer<vtkRenderer>::New();
    groundOf(renderer_);
    renderWindow()->AddRenderer(renderer_);
}

void ReliefPreviewWidget::showStl(const QString &path) {
    renderer_->RemoveAllViewProps();

    vtkNew<vtkSTLReader> reader;
    reader->SetFileName(path.toUtf8().constData());
    reader->Update();

    vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputConnection(reader->GetOutputPort());
    mapper->ScalarVisibilityOff();

    vtkNew<vtkActor> actor;
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.78, 0.79, 0.80); // light resin, against the dark ground
    actor->GetProperty()->SetSpecular(0.3);
    actor->GetProperty()->SetSpecularPower(20.0);
    renderer_->AddActor(actor);

    lookAtAll();
}

void ReliefPreviewWidget::lookAtAll() {
    // From the front, a little to one side and well above, so that the raised
    // speckle domes read as 3D and the plate lies level.
    vtkCamera *camera = renderer_->GetActiveCamera();
    camera->SetFocalPoint(0.0, 0.0, 0.0);
    camera->SetPosition(-0.35, -1.0, 0.9);
    camera->SetViewUp(0.0, 0.0, 1.0);
    renderer_->ResetCamera();
    renderWindow()->Render();
}

void ReliefPreviewWidget::clear() {
    renderer_->RemoveAllViewProps();
    renderWindow()->Render();
}
