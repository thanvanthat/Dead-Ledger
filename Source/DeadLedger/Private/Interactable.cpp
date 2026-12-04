#include "Interactable.h"
#include "DLStyle.h"

AInteractable::AInteractable()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	DLMakeHittableBody(Mesh);
}

void AInteractable::BeginPlay()
{
	Super::BeginPlay();
	DLPaint(Mesh, Color);
}
